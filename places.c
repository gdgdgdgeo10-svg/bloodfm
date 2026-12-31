#include <gtk/gtk.h>

static char *location(GFile *f) {
    return g_file_is_native(f) ? g_file_get_path(f) : g_file_get_uri(f);
}

const char *bf_location(const char *arg, int parent) {
    static char *path;
    g_autoptr(GFile) f = g_file_new_for_commandline_arg(arg);
    g_autoptr(GFile) p = parent ? g_file_get_parent(f) : NULL;
    g_free(path);
    path = location(p ? p : f);
    return path ? path : "";
}

static gint compare_entries(gconstpointer a, gconstpointer b) {
    GFileInfo *x = *(GFileInfo *const *)a, *y = *(GFileInfo *const *)b;
    int folders = (g_file_info_get_file_type(y) == G_FILE_TYPE_DIRECTORY)
                - (g_file_info_get_file_type(x) == G_FILE_TYPE_DIRECTORY);
    return folders ? folders : g_utf8_collate(g_file_info_get_display_name(x),
                                               g_file_info_get_display_name(y));
}

static void enumerate(GTask *task, gpointer source, gpointer data, GCancellable *cancel) {
    GError *err = NULL;
    g_autoptr(GFileEnumerator) it = g_file_enumerate_children(source,
        "standard::name,standard::display-name,standard::type,standard::target-uri,trash::orig-path",
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, cancel, &err);
    g_autoptr(GPtrArray) rows = g_ptr_array_new_with_free_func(g_object_unref);
    while (it) {
        GFileInfo *info = g_file_enumerator_next_file(it, cancel, &err);
        if (!info) break;
        g_autoptr(GFile) child = g_file_enumerator_get_child(it, info);
        const char *uri = g_file_info_get_attribute_string(info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI);
        // Keep the actual trash URI even when a trashed item is a shortcut.
        gboolean trash = g_file_has_uri_scheme(child, "trash");
        g_autoptr(GFile) target = uri && !trash ? g_file_new_for_uri(uri) : g_object_ref(child);
        g_object_set_data_full(G_OBJECT(info), "path", location(target), g_free);
        const char *orig = g_file_info_get_attribute_byte_string(info, G_FILE_ATTRIBUTE_TRASH_ORIG_PATH);
        if (orig) g_object_set_data_full(G_OBJECT(info), "origin", g_filename_display_name(orig), g_free);
        if (!trash && !uri && g_file_info_get_file_type(info) == G_FILE_TYPE_MOUNTABLE)
            g_object_set_data(G_OBJECT(info), "mount", GINT_TO_POINTER(1));
        if (!trash && (uri || g_file_info_get_file_type(info) == G_FILE_TYPE_MOUNTABLE))
            g_file_info_set_file_type(info, g_file_has_uri_scheme(child, "recent") ?
                g_file_query_file_type(target, 0, cancel) : G_FILE_TYPE_DIRECTORY);
        g_ptr_array_add(rows, info);
    }
    if (err) { g_task_return_error(task, err); return; }
    g_ptr_array_sort(rows, compare_entries);
    g_task_return_pointer(task, g_steal_pointer(&rows), (GDestroyNotify)g_ptr_array_unref);
}

static void ready(GObject *source, GAsyncResult *res, gpointer data) {
    GtkWidget *dialog = data;
    if (gtk_widget_get_visible(dialog)) gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    g_object_unref(dialog);
}

GPtrArray *bf_places(GtkWindow *win, const char *uri) {
    g_autoptr(GFile) root = g_file_new_for_uri(uri);
    g_autoptr(GCancellable) cancel = g_cancellable_new();
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Загрузка папки…", win, GTK_DIALOG_MODAL,
        "Отмена", GTK_RESPONSE_CANCEL, NULL);
    g_autoptr(GTask) task = g_task_new(root, cancel, ready, g_object_ref(dialog));
    g_task_run_in_thread(task, enumerate);
    int response = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    if (response != GTK_RESPONSE_OK) {
        g_cancellable_cancel(cancel);
        return NULL;
    }
    g_autoptr(GError) err = NULL;
    GPtrArray *rows = g_task_propagate_pointer(task, &err);
    if (err) {
        dialog = gtk_message_dialog_new(win, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
            GTK_BUTTONS_CLOSE, "Не удалось открыть папку. %s", err->message);
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
    }
    return rows;
}

void bf_places_free(GPtrArray *rows) { if (rows) g_ptr_array_unref(rows); }
unsigned long bf_count(GPtrArray *rows) { return rows ? rows->len : 0; }
int bf_folder(GPtrArray *rows, unsigned long i) {
    return g_file_info_get_file_type(rows->pdata[i]) == G_FILE_TYPE_DIRECTORY;
}
const char *bf_field(GPtrArray *rows, unsigned long i, int field) {
    GFileInfo *info = rows->pdata[i];
    if (!field) return g_file_info_get_display_name(info);
    const char *s = g_object_get_data(G_OBJECT(info), field == 1 ? "path" : "origin");
    return s ? s : "";
}

// Resolve devices without a target URI through the desktop's mount dialog.
typedef struct {
    GMainLoop *loop;
    GFile *root;
    GError *error;
} Mount;

static void mounted(GObject *source, GAsyncResult *result, gpointer data) {
    Mount *op = data;
    op->root = g_file_mount_mountable_finish(G_FILE(source), result, &op->error);
    g_main_loop_quit(op->loop);
}

const char *bf_device(GtkWindow *win, GPtrArray *rows, unsigned long i) {
    GFileInfo *info = rows->pdata[i];
    const char *path = bf_field(rows, i, 1);
    if (!g_object_get_data(G_OBJECT(info), "mount")) return path;
    g_autoptr(GFile) file = g_file_new_for_uri(path);
    g_autoptr(GMountOperation) ui = gtk_mount_operation_new(win);
    Mount op = {g_main_loop_new(NULL, FALSE), NULL, NULL};
    gtk_widget_set_sensitive(GTK_WIDGET(win), FALSE);
    g_file_mount_mountable(file, 0, ui, NULL, mounted, &op);
    g_main_loop_run(op.loop);
    g_main_loop_unref(op.loop);
    gtk_widget_set_sensitive(GTK_WIDGET(win), TRUE);
    if (!op.root) {
        if (op.error && !g_error_matches(op.error, G_IO_ERROR, G_IO_ERROR_FAILED_HANDLED)) {
            GtkWidget *dlg = gtk_message_dialog_new(win, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
                GTK_BUTTONS_CLOSE, "%s", op.error->message);
            gtk_dialog_run(GTK_DIALOG(dlg));
            gtk_widget_destroy(dlg);
        }
        g_clear_error(&op.error);
        return "";
    }
    g_object_set_data_full(G_OBJECT(info), "path", location(op.root), g_free);
    g_object_unref(op.root);
    g_object_set_data(G_OBJECT(info), "mount", NULL);
    return bf_field(rows, i, 1);
}

void bf_preferences_key(GtkWindow *window, GtkWidget *button) {
    GtkAccelGroup *keys = gtk_accel_group_new();
    gtk_window_add_accel_group(window, keys);
    gtk_widget_add_accelerator(button, "clicked", keys, GDK_KEY_comma, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
    g_object_unref(keys);
}
