#include <gtk/gtk.h>
#include "support.h"

typedef struct {
    const gchar *nom;
    GtkWidget   *trouve;
} Recherche;

static void visiter(GtkWidget *w, gpointer data)
{
    Recherche *r = (Recherche *)data;

    if (r->trouve != NULL)
        return;
    if (g_strcmp0(gtk_widget_get_name(w), r->nom) == 0) {
        r->trouve = w;
        return;
    }
    if (GTK_IS_CONTAINER(w))
        gtk_container_forall(GTK_CONTAINER(w), visiter, r);
}

GtkWidget *lookup_widget(GtkWidget *widget, const gchar *widget_name)
{
    GtkWidget *top = gtk_widget_get_toplevel(widget);
    Recherche r;

    r.nom = widget_name;
    r.trouve = NULL;
    visiter(top, &r);
    if (r.trouve == NULL)
        g_warning("lookup_widget : widget '%s' introuvable", widget_name);
    return r.trouve;
}
