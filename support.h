#ifndef SUPPORT_H_INCLUDED
#define SUPPORT_H_INCLUDED

#include <gtk/gtk.h>

/* Retourne le widget de nom "widget_name" situe dans la meme fenetre que
   "widget" (equivalent de la fonction generee par Glade 2). */
GtkWidget *lookup_widget(GtkWidget *widget, const gchar *widget_name);

#endif
