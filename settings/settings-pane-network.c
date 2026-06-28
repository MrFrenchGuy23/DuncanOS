#include "settings-pane-network.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <duc-log.h>
#include <gtk/gtk.h>

struct _SettingsPaneNetwork {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkWidget *wifi_toggle;
    GtkWidget *ssid_list;
    GtkWidget *firewall_toggle;
    GtkWidget *dns_mode;
    GtkWidget *encrypted_dns;
    GtkWidget *vpn_list;
    GtkWidget *dns_entry;
};

G_DEFINE_TYPE(SettingsPaneNetwork, settings_pane_network, GTK_TYPE_WIDGET)

static void on_wifi_toggle(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    SettingsPaneNetwork *self = SETTINGS_PANE_NETWORK(user_data);
    gboolean active = gtk_switch_get_active(GTK_SWITCH(self->wifi_toggle));
    gtk_widget_set_sensitive(self->ssid_list, active);
    duc_info("WiFi: %s", active ? "enabled" : "disabled");
}

static void on_ssid_connect(GtkListBox *box, GtkListBoxRow *row, gpointer user_data) {
    GtkWidget *child = gtk_list_box_row_get_child(row);
    const char *ssid = "";
    if (GTK_IS_LABEL(child))
        ssid = gtk_label_get_text(GTK_LABEL(child));
    duc_info("Connecting to SSID: %s", ssid);
}

static void on_vpn_import_response(GtkNativeDialog *dlg, int resp, gpointer ud) {
    if (resp == GTK_RESPONSE_ACCEPT) {
        GFile *f = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dlg));
        if (f) {
            char *p = g_file_get_path(f);
            SettingsPaneNetwork *s = SETTINGS_PANE_NETWORK(ud);
            GtkWidget *lbl = gtk_label_new(p);
            gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
            gtk_list_box_append(GTK_LIST_BOX(s->vpn_list), lbl);
            g_free(p);
            g_object_unref(f);
        }
    }
    g_object_unref(dlg);
}

static void on_vpn_import(GtkButton *btn, gpointer user_data) {
    SettingsPaneNetwork *self = SETTINGS_PANE_NETWORK(user_data);
    GtkFileChooserNative *fc = gtk_file_chooser_native_new("Import VPN Configuration",
        GTK_WINDOW(gtk_widget_get_ancestor(GTK_WIDGET(self), GTK_TYPE_WINDOW)),
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Import", "_Cancel");
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(filter, "*.ovpn");
    gtk_file_filter_add_pattern(filter, "*.conf");
    gtk_file_filter_set_name(filter, "VPN Configurations");
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(fc), filter);
    g_signal_connect(fc, "response", G_CALLBACK(on_vpn_import_response), self);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(fc));
}

static void settings_pane_network_init(SettingsPaneNetwork *self) {
    self->generic = settings_pane_generic_new("Network", "Manage network connections and settings", "network-wireless-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    settings_pane_generic_add_section(self->generic, "WiFi");

    GtkWidget *wifi_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *wifi_lbl = gtk_label_new("WiFi:");
    gtk_box_append(GTK_BOX(wifi_row), wifi_lbl);
    self->wifi_toggle = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(self->wifi_toggle), TRUE);
    g_signal_connect(self->wifi_toggle, "notify::active", G_CALLBACK(on_wifi_toggle), self);
    gtk_box_append(GTK_BOX(wifi_row), self->wifi_toggle);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), wifi_row);

    self->ssid_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(self->ssid_list), GTK_SELECTION_SINGLE);
    g_signal_connect(self->ssid_list, "row-activated", G_CALLBACK(on_ssid_connect), self);

    const char *ssids[] = {"Home Network", "Office WiFi 5G", "Coffee Shop", "Guest Network", "Neighbor_Pool"};
    for (int i = 0; i < G_N_ELEMENTS(ssids); i++) {
        GtkWidget *row_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *icon = gtk_image_new_from_icon_name("network-wireless-symbolic");
        GtkWidget *lbl = gtk_label_new(ssids[i]);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
        gtk_box_append(GTK_BOX(row_box), icon);
        gtk_box_append(GTK_BOX(row_box), lbl);
        gtk_list_box_append(GTK_LIST_BOX(self->ssid_list), row_box);
    }
    gtk_widget_set_size_request(self->ssid_list, -1, 150);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), self->ssid_list);

    settings_pane_generic_add_section(self->generic, "VPN");
    self->vpn_list = gtk_list_box_new();
    gtk_widget_set_size_request(self->vpn_list, -1, 80);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), self->vpn_list);

    GtkWidget *vpn_import = gtk_button_new_with_label("Import VPN Configuration...");
    g_signal_connect(vpn_import, "clicked", G_CALLBACK(on_vpn_import), self);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), vpn_import);

    settings_pane_generic_add_section(self->generic, "Firewall");
    GtkWidget *fw_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *fw_lbl = gtk_label_new("Firewall:");
    gtk_box_append(GTK_BOX(fw_row), fw_lbl);
    self->firewall_toggle = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(self->firewall_toggle), TRUE);
    gtk_box_append(GTK_BOX(fw_row), self->firewall_toggle);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), fw_row);

    settings_pane_generic_add_section(self->generic, "DNS");
    GtkWidget *dns_mode_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *dns_mode_lbl = gtk_label_new("DNS Mode:");
    gtk_box_append(GTK_BOX(dns_mode_row), dns_mode_lbl);
    const char *dns_opts[] = {"Automatic", "Manual", NULL};
    GtkStringList *dns_sl = gtk_string_list_new(dns_opts);
    self->dns_mode = gtk_drop_down_new(G_LIST_MODEL(dns_sl), NULL);
    gtk_box_append(GTK_BOX(dns_mode_row), self->dns_mode);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), dns_mode_row);

    GtkWidget *dns_val_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *dns_val_lbl = gtk_label_new("DNS Servers:");
    gtk_box_append(GTK_BOX(dns_val_row), dns_val_lbl);
    self->dns_entry = gtk_entry_new();
    gtk_widget_set_hexpand(self->dns_entry, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(self->dns_entry), "8.8.8.8, 1.1.1.1");
    gtk_box_append(GTK_BOX(dns_val_row), self->dns_entry);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), dns_val_row);

    GtkWidget *edns_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *edns_lbl = gtk_label_new("Encrypted DNS:");
    gtk_box_append(GTK_BOX(edns_row), edns_lbl);
    self->encrypted_dns = gtk_switch_new();
    gtk_box_append(GTK_BOX(edns_row), self->encrypted_dns);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), edns_row);
}

static void settings_pane_network_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_network_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_network_class_init(SettingsPaneNetworkClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
}

SettingsPaneNetwork *settings_pane_network_new(void) {
    return g_object_new(SETTINGS_PANE_NETWORK_TYPE, NULL);
}
