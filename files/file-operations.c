#include "file-operations.h"
#include <duncanos.h>
#include <duc-log.h>
#include <string.h>

#define MAX_UNDO 10

typedef struct {
    FileOperationType type;
    GFile *source;
    GFile *dest;
    GFile *original_dest;
} UndoEntry;

struct _FileOperations {
    GObject parent_instance;
    GQueue *queue;
    GList *undo_stack;
    guint n_undo;
    FileConflictCallback conflict_cb;
    gpointer conflict_data;
    FileOperationProgressCallback progress_cb;
    gpointer progress_data;
    GtkWindow *progress_window;
};

G_DEFINE_TYPE (FileOperations, duc_file_operations, G_TYPE_OBJECT)

static void
file_operation_free (FileOperation *op)
{
    if (!op) return;
    g_clear_object (&op->source);
    g_clear_object (&op->destination);
    g_free (op->source_name);
    g_free (op->dest_name);
    g_clear_object (&op->cancellable);
    g_free (op);
}

static UndoEntry *
undo_entry_new (FileOperationType type, GFile *source, GFile *dest)
{
    UndoEntry *entry = g_new0 (UndoEntry, 1);
    entry->type = type;
    entry->source = source ? g_object_ref (source) : NULL;
    entry->dest = dest ? g_object_ref (dest) : NULL;
    return entry;
}

static void
undo_entry_free (UndoEntry *entry)
{
    if (!entry) return;
    g_clear_object (&entry->source);
    g_clear_object (&entry->dest);
    g_clear_object (&entry->original_dest);
    g_free (entry);
}

static void
duc_file_operations_init (FileOperations *self)
{
    self->queue = g_queue_new ();
    self->undo_stack = NULL;
    self->n_undo = 0;
}

static void
duc_file_operations_finalize (GObject *obj)
{
    FileOperations *self = DUC_FILE_OPERATIONS (obj);
    g_queue_free_full (self->queue, (GDestroyNotify) file_operation_free);
    g_list_free_full (self->undo_stack, (GDestroyNotify) undo_entry_free);
    G_OBJECT_CLASS (duc_file_operations_parent_class)->finalize (obj);
}

static void
duc_file_operations_class_init (FileOperationsClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_operations_finalize;
}

FileOperations *
duc_file_operations_new (void)
{
    return g_object_new (DUC_TYPE_FILE_OPERATIONS, NULL);
}

static FileOperation *
file_operation_new (FileOperationType type, GFile *source, GFile *dest)
{
    FileOperation *op = g_new0 (FileOperation, 1);
    op->type = type;
    op->source = source ? g_object_ref (source) : NULL;
    op->destination = dest ? g_object_ref (dest) : NULL;
    op->cancellable = g_cancellable_new ();
    op->is_running = TRUE;
    return op;
}

static void
push_undo (FileOperations *self, UndoEntry *entry)
{
    self->undo_stack = g_list_prepend (self->undo_stack, entry);
    self->n_undo++;

    if (self->n_undo > MAX_UNDO)
    {
        GList *last = g_list_last (self->undo_stack);
        undo_entry_free (last->data);
        self->undo_stack = g_list_delete_link (self->undo_stack, last);
        self->n_undo--;
    }
}

static gboolean
copy_file_recursive (GFile *source, GFile *dest, GCancellable *cancellable,
                     FileOperation *op, GError **error)
{
    if (g_cancellable_is_cancelled (cancellable))
        return FALSE;

    GFileType type = g_file_query_file_type (source, G_FILE_QUERY_INFO_NONE, cancellable);

    if (type == G_FILE_TYPE_DIRECTORY)
    {
        g_file_make_directory (dest, cancellable, NULL);

        GFileEnumerator *enumerator = g_file_enumerate_children (source,
            G_FILE_ATTRIBUTE_STANDARD_NAME,
            G_FILE_QUERY_INFO_NONE, cancellable, NULL);

        if (enumerator)
        {
            GFileInfo *child;
            while ((child = g_file_enumerator_next_file (enumerator, cancellable, NULL)) != NULL)
            {
                const char *name = g_file_info_get_name (child);
                GFile *src_child = g_file_get_child (source, name);
                GFile *dst_child = g_file_get_child (dest, name);

                if (!copy_file_recursive (src_child, dst_child, cancellable, op, error))
                {
                    g_object_unref (dst_child);
                    g_object_unref (src_child);
                    g_object_unref (child);
                    g_object_unref (enumerator);
                    return FALSE;
                }

                g_object_unref (dst_child);
                g_object_unref (src_child);
                g_object_unref (child);
            }
            g_object_unref (enumerator);
        }

        return TRUE;
    }
    else
    {
        g_autoptr(GFileInputStream) in = g_file_read (source, cancellable, error);
        if (!in) return FALSE;

        g_autoptr(GFileOutputStream) out = g_file_replace (dest, NULL, FALSE,
            G_FILE_CREATE_NONE, cancellable, error);
        if (!out) return FALSE;

        gssize n;
        char buf[65536];
        while ((n = g_input_stream_read (G_INPUT_STREAM (in), buf, sizeof (buf),
                    cancellable, error)) > 0)
        {
            if (g_cancellable_is_cancelled (cancellable))
                return FALSE;

            if (g_output_stream_write (G_OUTPUT_STREAM (out), buf, n,
                    cancellable, error) < 0)
                return FALSE;

            op->bytes_copied += n;
        }
        return TRUE;
    }
}

static void
operation_thread (GTask *task, gpointer source_obj, gpointer task_data, GCancellable *cancellable)
{
    FileOperation *op = (FileOperation *) task_data;
    (void)source_obj;

    gboolean success = FALSE;
    GError *error = NULL;

    switch (op->type)
    {
    case DUC_OP_COPY:
    case DUC_OP_MOVE:
    {
        GFile *dest = op->destination;
        if (op->source_name)
        {
            GFile *parent = dest;
            dest = g_file_get_child (parent, op->source_name);
        }

        if (op->type == DUC_OP_COPY)
            success = copy_file_recursive (op->source, dest, cancellable, op, &error);
        else
        {
            success = g_file_move (op->source, dest,
                                   G_FILE_COPY_NOFOLLOW_SYMLINKS,
                                   cancellable, NULL, NULL, &error);
        }

        if (op->type == DUC_OP_COPY && op->source_name)
            g_object_unref (dest);
        break;
    }
    case DUC_OP_DELETE:
        success = g_file_delete (op->source, cancellable, &error);
        break;
    case DUC_OP_TRASH:
        success = g_file_trash (op->source, cancellable, &error);
        break;
    case DUC_OP_RENAME:
    {
        GFile *parent = g_file_get_parent (op->source);
        GFile *dest = g_file_get_child (parent, op->dest_name);
        GFile *renamed = g_file_set_display_name (op->source, op->dest_name, cancellable, &error);
        success = (renamed != NULL);
        g_clear_object (&renamed);
        g_object_unref (dest);
        g_object_unref (parent);
        break;
    }
    }

    op->is_running = FALSE;
    if (error)
    {
        g_task_return_error (task, error);
        return;
    }
    g_task_return_boolean (task, success);
}

static void
operation_complete (GObject *source_obj, GAsyncResult *result, gpointer user_data)
{
    GTask *task = G_TASK (result);
    GError *error = NULL;
    gboolean success = g_task_propagate_boolean (task, &error);

    FileOperations *self = DUC_FILE_OPERATIONS (user_data);

    if (!success && error)
    {
        duc_error ("Operation failed: %s", error->message);
        g_error_free (error);
    }
}

static FileOperation *
start_operation (FileOperations *self, FileOperation *op)
{
    GTask *task = g_task_new (NULL, op->cancellable, operation_complete, self);
    g_task_set_task_data (task, op, NULL);
    g_task_run_in_thread (task, operation_thread);
    g_object_unref (task);
    return op;
}

FileOperation *
duc_file_operation_copy (FileOperations *self, GList *files, GFile *dest_dir, GtkWindow *parent)
{
    GFile *source = G_FILE (files->data);
    FileOperation *op = file_operation_new (DUC_OP_COPY, source, dest_dir);
    op->source_name = g_file_get_basename (source);
    g_queue_push_tail (self->queue, op);

    UndoEntry *undo = undo_entry_new (DUC_OP_DELETE,
        g_file_get_child (dest_dir, op->source_name), NULL);
    push_undo (self, undo);

    (void)parent;
    return start_operation (self, op);
}

FileOperation *
duc_file_operation_move (FileOperations *self, GList *files, GFile *dest_dir, GtkWindow *parent)
{
    GFile *source = G_FILE (files->data);
    FileOperation *op = file_operation_new (DUC_OP_MOVE, source, dest_dir);
    op->source_name = g_file_get_basename (source);
    g_queue_push_tail (self->queue, op);

    GFile *dest = g_file_get_child (dest_dir, op->source_name);
    UndoEntry *undo = undo_entry_new (DUC_OP_MOVE, dest, g_file_get_parent (source));
    push_undo (self, undo);
    g_object_unref (dest);

    (void)parent;
    return start_operation (self, op);
}

FileOperation *
duc_file_operation_delete (FileOperations *self, GList *files, GtkWindow *parent)
{
    GFile *source = G_FILE (files->data);
    FileOperation *op = file_operation_new (DUC_OP_DELETE, source, NULL);
    op->source_name = g_file_get_basename (source);
    g_queue_push_tail (self->queue, op);

    UndoEntry *undo = undo_entry_new (DUC_OP_TRASH, NULL, NULL);
    push_undo (self, undo);

    (void)parent;
    return start_operation (self, op);
}

FileOperation *
duc_file_operation_trash (FileOperations *self, GList *files, GtkWindow *parent)
{
    GFile *source = G_FILE (files->data);
    FileOperation *op = file_operation_new (DUC_OP_TRASH, source, NULL);
    op->source_name = g_file_get_basename (source);
    g_queue_push_tail (self->queue, op);

    UndoEntry *undo = undo_entry_new (DUC_OP_TRASH, NULL, NULL);
    push_undo (self, undo);

    (void)parent;
    return start_operation (self, op);
}

FileOperation *
duc_file_operation_rename (FileOperations *self, GFile *file, const char *new_name, GtkWindow *parent)
{
    FileOperation *op = file_operation_new (DUC_OP_RENAME, file, NULL);
    op->source_name = g_file_get_basename (file);
    op->dest_name = g_strdup (new_name);
    g_queue_push_tail (self->queue, op);

    GFile *parent_dir = g_file_get_parent (file);
    GFile *new_file = g_file_get_child (parent_dir, new_name);
    UndoEntry *undo = undo_entry_new (DUC_OP_RENAME, new_file, file);
    push_undo (self, undo);
    g_object_unref (new_file);
    g_object_unref (parent_dir);

    (void)parent;
    return start_operation (self, op);
}

void
duc_file_operation_cancel (FileOperation *op)
{
    if (op->cancellable)
        g_cancellable_cancel (op->cancellable);
    op->is_running = FALSE;
}

void
duc_file_operation_pause (FileOperation *op)
{
    op->is_paused = TRUE;
}

void
duc_file_operation_resume (FileOperation *op)
{
    op->is_paused = FALSE;
}

GList *
duc_operations_get_queue (FileOperations *self)
{
    GList *list = NULL;
    for (GList *l = self->queue->head; l; l = l->next)
        list = g_list_append (list, l->data);
    return list;
}

void
duc_operations_undo_last (FileOperations *self)
{
    if (!self->undo_stack)
        return;

    UndoEntry *entry = self->undo_stack->data;
    self->undo_stack = g_list_delete_link (self->undo_stack, self->undo_stack);
    self->n_undo--;

    if (entry->type == DUC_OP_TRASH)
    {
        GFile *trash = g_file_new_for_path (g_file_get_path (entry->source));
        g_file_trash (trash, NULL, NULL);
        g_object_unref (trash);
    }
    else if (entry->type == DUC_OP_MOVE && entry->source && entry->dest)
        g_file_move (entry->source, entry->dest,
                     G_FILE_COPY_NOFOLLOW_SYMLINKS, NULL, NULL, NULL, NULL);

    undo_entry_free (entry);
}

void
duc_operations_set_conflict_callback (FileOperations *self, FileConflictCallback cb, gpointer user_data)
{
    self->conflict_cb = cb;
    self->conflict_data = user_data;
}

void
duc_operations_set_progress_callback (FileOperations *self, FileOperationProgressCallback cb, gpointer user_data)
{
    self->progress_cb = cb;
    self->progress_data = user_data;
}

void
duc_operations_show_progress_dialog (FileOperations *self, GtkWindow *parent)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons (
        "File Operations", parent,
        GTK_DIALOG_MODAL,
        "Cancel", GTK_RESPONSE_CANCEL,
        NULL);

    GtkWidget *content = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
    GtkWidget *progress = gtk_progress_bar_new ();
    gtk_progress_bar_set_show_text (GTK_PROGRESS_BAR (progress), TRUE);
    gtk_box_append (GTK_BOX (content), progress);

    GtkWidget *label = gtk_label_new ("Preparing...");
    gtk_box_append (GTK_BOX (content), label);

    g_signal_connect_swapped (dialog, "response",
                              G_CALLBACK (gtk_window_destroy), dialog);
    gtk_window_present (GTK_WINDOW (dialog));
    self->progress_window = GTK_WINDOW (dialog);
}

void
duc_operations_show_conflict_dialog (FileOperations *self, GFile *source, GFile *dest, GtkWindow *parent)
{
    GtkWidget *dialog = gtk_dialog_new_with_buttons (
        "File Conflict", parent,
        GTK_DIALOG_MODAL,
        "Skip", GTK_RESPONSE_REJECT,
        "Replace", GTK_RESPONSE_ACCEPT,
        "Keep Both", GTK_RESPONSE_YES,
        "Rename", GTK_RESPONSE_OK,
        NULL);

    char *msg = g_strdup_printf ("A file named \"%s\" already exists in \"%s\".",
        g_file_get_basename (source),
        g_file_get_path (dest));

    GtkWidget *content = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
    GtkWidget *label = gtk_label_new (msg);
    gtk_box_append (GTK_BOX (content), label);
    g_free (msg);

    g_signal_connect_swapped (dialog, "response",
                              G_CALLBACK (gtk_window_destroy), dialog);
    gtk_window_present (GTK_WINDOW (dialog));
}
