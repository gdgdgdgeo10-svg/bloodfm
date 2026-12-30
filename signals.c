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
    Callback handler = strcmp(signal, "row-activated") == 0 ? (Callback)activate : (Callback)click;
    g_signal_connect_data(widget, signal, handler, (void *)(long)id, 0, 0);
}
