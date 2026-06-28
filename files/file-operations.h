#ifndef DUC_FILE_OPERATIONS_H
#define DUC_FILE_OPERATIONS_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_FILE_OPERATIONS (duc_file_operations_get_type ())
G_DECLARE_FINAL_TYPE (FileOperations, duc_file_operations, DUC, FILE_OPERATIONS, GObject)

typedef enum {
    DUC_OP_COPY,
    DUC_OP_MOVE,
    DUC_OP_DELETE,
    DUC_OP_RENAME,
    DUC_OP_TRASH,
} FileOperationType;

typedef enum {
    DUC_CONFLICT_SKIP,
    DUC_CONFLICT_REPLACE,
    DUC_CONFLICT_KEEP_BOTH,
    DUC_CONFLICT_RENAME,
} FileConflictResolution;

typedef struct {
    FileOperationType type;
    GFile *source;
    GFile *destination;
    char *source_name;
    char *dest_name;
    guint64 total_bytes;
    guint64 bytes_copied;
    guint n_files_total;
    guint n_files_done;
    gboolean is_running;
    gboolean is_paused;
    GCancellable *cancellable;
} FileOperation;

typedef void (*FileOperationProgressCallback) (FileOperation *op, gpointer user_data);
typedef FileConflictResolution (*FileConflictCallback) (GFile *source, GFile *dest, gpointer user_data);

FileOperations *duc_file_operations_new (void);

FileOperation *duc_file_operation_copy (FileOperations *self, GList *files, GFile *dest_dir, GtkWindow *parent);
FileOperation *duc_file_operation_move (FileOperations *self, GList *files, GFile *dest_dir, GtkWindow *parent);
FileOperation *duc_file_operation_delete (FileOperations *self, GList *files, GtkWindow *parent);
FileOperation *duc_file_operation_trash (FileOperations *self, GList *files, GtkWindow *parent);
FileOperation *duc_file_operation_rename (FileOperations *self, GFile *file, const char *new_name, GtkWindow *parent);

void duc_file_operation_cancel (FileOperation *op);
void duc_file_operation_pause (FileOperation *op);
void duc_file_operation_resume (FileOperation *op);

GList *duc_operations_get_queue (FileOperations *self);
void duc_operations_undo_last (FileOperations *self);

void duc_operations_set_conflict_callback (FileOperations *self, FileConflictCallback cb, gpointer user_data);
void duc_operations_set_progress_callback (FileOperations *self, FileOperationProgressCallback cb, gpointer user_data);

void duc_operations_show_progress_dialog (FileOperations *self, GtkWindow *parent);
void duc_operations_show_conflict_dialog (FileOperations *self, GFile *source, GFile *dest, GtkWindow *parent);

G_END_DECLS

#endif
