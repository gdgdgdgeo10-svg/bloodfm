// Adapt GTK signals to the response IDs consumed by the Blood event loop.
#include <string.h>
typedef void (*Callback)(void);
extern unsigned long g_signal_connect_data(void *, const char *, void (*)(void), void *, void *, int);
extern void gtk_dialog_response(void *, int);
extern void *gtk_widget_get_toplevel(void *);
static void click(void *widget, void *id) {
    gtk_dialog_response(gtk_widget_get_toplevel(widget), (int)(long)id);
}
static void activate(void *list, void *row, void *id) {
    (void)row;
    click(list, id);
}
void bf_bind(void *widget, const char *signal, int id) {
    Callback handler = strncmp(signal, "row-", 4) == 0 ? (Callback)activate : (Callback)click;
    g_signal_connect_data(widget, signal, handler, (void *)(long)id, 0, 0);
}

// Wake Blood for one non-blocking child status check while GTK handles input.
extern unsigned g_timeout_add(unsigned, int (*)(void *), void *);
extern int g_source_remove(unsigned);
extern int gtk_dialog_run(void *);
static int tick(void *dialog) {
    gtk_dialog_response(dialog, 42);
    return 0;
}
int bf_poll(void *dialog) {
    unsigned timer = g_timeout_add(100, tick, dialog);
    int response = gtk_dialog_run(dialog);
    if (response != 42) g_source_remove(timer);
    return response;
}

#include <time.h>
extern const char *g_get_user_special_dir(int);
extern char *g_utf8_casefold(const char *, long);
extern void g_free(void *);

const char *bf_special(int id) {
    const char *dir = g_get_user_special_dir(id);
    return dir ? dir : "";
}
const char *bf_date(long seconds) {
    static char buf[32];
    struct tm *tm = localtime(&seconds);
    return tm && strftime(buf, sizeof buf, "%d.%m.%Y  %H:%M", tm) ? buf : "—";
}
int bf_matches(const char *name, const char *query) {
    char *a = g_utf8_casefold(name, -1), *b = g_utf8_casefold(query, -1);
    int match = strstr(a, b) != NULL;
    g_free(a);
    g_free(b);
    return match;
}

// A list owns its menus. Resolve the row before showing the menu so the
// action always applies to the item under the pointer.
extern int gdk_event_get_button(void *, unsigned *);
extern void gtk_widget_get_pointer(void *, int *, int *);
extern void *gtk_list_box_get_row_at_y(void *, int);
extern void *gtk_list_box_get_selected_row(void *);
extern void gtk_list_box_select_row(void *, void *);
extern void gtk_widget_grab_focus(void *);
extern void gtk_menu_popup_at_pointer(void *, void *);
extern void *gtk_widget_get_parent(void *);
extern void *gtk_menu_get_attach_widget(void *);
extern void *g_object_get_data(void *, const char *);
extern void g_object_set_data(void *, const char *, void *);

extern unsigned g_idle_add(int (*)(void *), void *);
extern void *g_object_ref(void *);
extern void g_object_unref(void *);
extern void *gdk_event_copy(void *);
extern void gdk_event_free(void *);

static int popup(void *menu) {
    void *event = g_object_get_data(menu, "bf-event");
    g_object_set_data(menu, "bf-event", NULL);
    if (gtk_menu_get_attach_widget(menu)) gtk_menu_popup_at_pointer(menu, event);
    gdk_event_free(event);
    g_object_unref(menu);
    return 0;
}
static int show_menu(void *list, void *row, void *event) {
    if (!row) return 0;
    void *menu = g_object_get_data(row, "bf-menu");
    if (!menu) return 0;
    gtk_list_box_select_row(list, row);
    gtk_widget_grab_focus(row);
    // A row change restarts gtk_dialog_run. Show the menu after it restores the grab.
    if (!event) gtk_menu_popup_at_pointer(menu, NULL);
    else if (!g_object_get_data(menu, "bf-event")) {
        g_object_set_data(menu, "bf-event", gdk_event_copy(event));
        g_idle_add(popup, g_object_ref(menu));
    }
    return 1;
}
static int right_click(void *list, void *event, void *unused) {
    unsigned button;
    if (!gdk_event_get_button(event, &button) || button != 3) return 0;
    int x, y;
    gtk_widget_get_pointer(list, &x, &y);
    return show_menu(list, gtk_list_box_get_row_at_y(list, y), event);
}
static int keyboard_menu(void *list, void *unused) {
    return show_menu(list, gtk_list_box_get_selected_row(list), NULL);
}
static void selected_action(void *item, void *id) {
    click(gtk_menu_get_attach_widget(gtk_widget_get_parent(item)), id);
}
void bf_list_actions(void *list) {
    g_signal_connect_data(list, "button-press-event", (Callback)right_click, NULL, NULL, 0);
    g_signal_connect_data(list, "popup-menu", (Callback)keyboard_menu, NULL, NULL, 0);
}
void bf_row_menu(void *row, void *menu) {
    g_object_set_data(row, "bf-menu", menu);
}
void bf_action(void *item, int id) {
    g_signal_connect_data(item, "activate", (Callback)selected_action, (void *)(long)id, NULL, 0);
}
