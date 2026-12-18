/* =====================================================================
 *  callbacks.c  -  Module RESERVATIONS (Carthage Airways)
 *  A placer dans :  <votre_projet>/src/callbacks.c
 *
 *  Partie 1 : gestion des reservations (fichier texte, regles metier,
 *             remplissage du GtkTreeView)
 *  Partie 2 : callbacks Glade (espace administrateur + espace passager)
 * ===================================================================== */

#ifdef HAVE_CONFIG_H
#  include <config.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <gtk/gtk.h>

#include "callbacks.h"
#include "interface.h"
#include "support.h"

/* ###################################################################### */
/* #  PARTIE 1 : LOGIQUE DES RESERVATIONS                               # */
/* ###################################################################### */
/* ================================================================== */
/*  Fonctions utilitaires internes                                     */
/* ================================================================== */

/* Decoupe une ligne "a;b;c" en champs (modifie la ligne). */
static int decouper(char *ligne, char *champs[], int max)
{
    int n = 0;
    char *p = ligne;

    ligne[strcspn(ligne, "\r\n")] = '\0';
    champs[n++] = p;
    while (*p && n < max) {
        if (*p == ';') {
            *p = '\0';
            champs[n++] = p + 1;
        }
        p++;
    }
    return n;
}

/* Copie securisee d'une chaine. */
static void copier(char *dest, size_t taille, const char *src)
{
    strncpy(dest, src, taille - 1);
    dest[taille - 1] = '\0';
}

/* Lit une ligne du fichier et remplit la structure. */
static int ligne_vers_reservation(char *ligne, Reservation *r)
{
    char *c[11];

    if (decouper(ligne, c, 11) < 11)
        return 0;

    r->id = atoi(c[0]);
    copier(r->passager, sizeof r->passager, c[1]);
    copier(r->vol, sizeof r->vol, c[2]);
    r->classe = atoi(c[3]);
    r->siege_num = atoi(c[4]);
    copier(r->siege_lettre, sizeof r->siege_lettre, c[5]);
    copier(r->repas, sizeof r->repas, c[6]);
    r->pmr = atoi(c[7]);
    r->bagages = atoi(c[8]);
    r->prix = (float)atof(c[9]);
    copier(r->statut, sizeof r->statut, c[10]);
    return 1;
}

/* Remplace les ';' dans un texte pour ne pas casser le format. */
static void nettoyer(const char *src, char *dest, size_t taille)
{
    size_t i;
    copier(dest, taille, src);
    for (i = 0; dest[i]; i++)
        if (dest[i] == ';' || dest[i] == '\n' || dest[i] == '\r')
            dest[i] = ' ';
}

/* Ecrit une reservation dans le fichier. */
static void ecrire_reservation(FILE *f, const Reservation *r)
{
    char p[50], v[30], l[4], m[30], s[20];

    nettoyer(r->passager, p, sizeof p);
    nettoyer(r->vol, v, sizeof v);
    nettoyer(r->siege_lettre, l, sizeof l);
    nettoyer(r->repas, m, sizeof m);
    nettoyer(r->statut, s, sizeof s);

    fprintf(f, "%d;%s;%s;%d;%d;%s;%s;%d;%d;%.2f;%s\n",
            r->id, p, v, r->classe, r->siege_num, l, m,
            r->pmr, r->bagages, r->prix, s);
}

static int egal_ci(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

/* ================================================================== */
/*  Conversions                                                        */
/* ================================================================== */
const char *classe_vers_texte(int classe)
{
    switch (classe) {
    case CLASSE_ECONOMIQUE: return "Economique";
    case CLASSE_AFFAIRES:   return "Affaires";
    case CLASSE_PREMIERE:   return "Premiere";
    default:                return "?";
    }
}

int texte_vers_classe(const char *texte)
{
    if (egal_ci(texte, "Affaires"))
        return CLASSE_AFFAIRES;
    if (egal_ci(texte, "Premiere") || egal_ci(texte, "Première"))
        return CLASSE_PREMIERE;
    return CLASSE_ECONOMIQUE;
}

/* ================================================================== */
/*  CRUD                                                               */
/* ================================================================== */

/* Retourne max(id) + 1 (1 si le fichier est vide ou inexistant). */
int generer_id_reservation(const char *fichier)
{
    FILE *f = fopen(fichier, "r");
    char ligne[MAX_LIGNE];
    Reservation r;
    int max = 0;

    if (f == NULL)
        return 1;
    while (fgets(ligne, sizeof ligne, f))
        if (ligne_vers_reservation(ligne, &r) && r.id > max)
            max = r.id;
    fclose(f);
    return max + 1;
}

int ajouter_reservation(const char *fichier, Reservation r)
{
    FILE *f;

    if (r.id <= 0)
        r.id = generer_id_reservation(fichier);
    else {
        Reservation tmp;
        if (chercher_reservation(fichier, r.id, &tmp) == RES_OK)
            r.id = generer_id_reservation(fichier);   /* id deja pris */
    }

    if (siege_occupe(fichier, r.vol, r.siege_num, r.siege_lettre, 0))
        return RES_SIEGE_PRIS;

    f = fopen(fichier, "a");
    if (f == NULL)
        return RES_ERREUR;
    ecrire_reservation(f, &r);
    fclose(f);
    return RES_OK;
}

int chercher_reservation(const char *fichier, int id, Reservation *r)
{
    FILE *f = fopen(fichier, "r");
    char ligne[MAX_LIGNE];
    Reservation tmp;

    if (f == NULL)
        return RES_ERREUR;
    while (fgets(ligne, sizeof ligne, f)) {
        if (ligne_vers_reservation(ligne, &tmp) && tmp.id == id) {
            if (r)
                *r = tmp;
            fclose(f);
            return RES_OK;
        }
    }
    fclose(f);
    return RES_INTROUVABLE;
}

/* mode 0 = modifier, mode 1 = supprimer */
static int reecrire(const char *fichier, int id, int mode, const Reservation *nouv)
{
    FILE *f = fopen(fichier, "r");
    FILE *g;
    char ligne[MAX_LIGNE];
    Reservation r;
    int trouve = 0;

    if (f == NULL)
        return RES_ERREUR;
    g = fopen(FICHIER_TEMP, "w");
    if (g == NULL) {
        fclose(f);
        return RES_ERREUR;
    }

    while (fgets(ligne, sizeof ligne, f)) {
        if (!ligne_vers_reservation(ligne, &r))
            continue;
        if (r.id == id) {
            trouve = 1;
            if (mode == 0) {
                Reservation m = *nouv;
                m.id = id;
                ecrire_reservation(g, &m);
            }
            /* mode 1 : on n'ecrit pas la ligne */
        } else {
            ecrire_reservation(g, &r);
        }
    }
    fclose(f);
    fclose(g);

    if (!trouve) {
        remove(FICHIER_TEMP);
        return RES_INTROUVABLE;
    }
    remove(fichier);
    rename(FICHIER_TEMP, fichier);
    return RES_OK;
}

int modifier_reservation(const char *fichier, int id, Reservation nouv)
{
    if (siege_occupe(fichier, nouv.vol, nouv.siege_num, nouv.siege_lettre, id))
        return RES_SIEGE_PRIS;
    return reecrire(fichier, id, 0, &nouv);
}

int supprimer_reservation(const char *fichier, int id)
{
    return reecrire(fichier, id, 1, NULL);
}

/* ================================================================== */
/*  Regles metier                                                      */
/* ================================================================== */

/* Un siege est occupe si une autre reservation NON annulee du meme vol
   possede le meme numero + la meme lettre. */
int siege_occupe(const char *fichier, const char *vol, int num,
                 const char *lettre, int id_exclu)
{
    FILE *f = fopen(fichier, "r");
    char ligne[MAX_LIGNE];
    Reservation r;

    if (f == NULL)
        return 0;
    while (fgets(ligne, sizeof ligne, f)) {
        if (!ligne_vers_reservation(ligne, &r))
            continue;
        if (r.id != id_exclu &&
            egal_ci(r.vol, vol) &&
            r.siege_num == num &&
            egal_ci(r.siege_lettre, lettre) &&
            !egal_ci(r.statut, "Annulee") &&
            !egal_ci(r.statut, "Annulée")) {
            fclose(f);
            return 1;
        }
    }
    fclose(f);
    return 0;
}

/* Prix = tarif de la classe + bagages supplementaires. L'assistance PMR
   est gratuite (le parametre est conserve si vous voulez changer la regle). */
float calculer_prix(int classe, int bagages, int pmr)
{
    float prix;

    (void)pmr;
    switch (classe) {
    case CLASSE_AFFAIRES: prix = TARIF_AFFAIRES;   break;
    case CLASSE_PREMIERE: prix = TARIF_PREMIERE;   break;
    default:              prix = TARIF_ECONOMIQUE; break;
    }
    if (bagages > 0)
        prix += bagages * PRIX_BAGAGE_SUPP;
    return prix;
}

/* Bareme de remboursement (modifiable) :
     >= 30 jours avant le depart : 90 %
     >= 7  jours                 : 70 %
     >= 2  jours                 : 50 %
     sinon                       : 0 %   */
float calculer_remboursement(float prix_paye, int jours_avant_depart)
{
    float taux;

    if (jours_avant_depart >= 30)
        taux = 0.90f;
    else if (jours_avant_depart >= 7)
        taux = 0.70f;
    else if (jours_avant_depart >= 2)
        taux = 0.50f;
    else
        taux = 0.0f;
    return prix_paye * taux;
}

int modifier_siege(const char *fichier, int id, int num, const char *lettre)
{
    Reservation r;
    int rc = chercher_reservation(fichier, id, &r);

    if (rc != RES_OK)
        return rc;
    if (siege_occupe(fichier, r.vol, num, lettre, id))
        return RES_SIEGE_PRIS;

    r.siege_num = num;
    copier(r.siege_lettre, sizeof r.siege_lettre, lettre);
    return reecrire(fichier, id, 0, &r);
}

int annuler_reservation(const char *fichier, int id)
{
    Reservation r;
    int rc = chercher_reservation(fichier, id, &r);

    if (rc != RES_OK)
        return rc;
    copier(r.statut, sizeof r.statut, "Annulee");
    return reecrire(fichier, id, 0, &r);
}

/* ================================================================== */
/*  Affichage dans le GtkTreeView                                      */
/* ================================================================== */
enum {
    COL_ID, COL_PASSAGER, COL_VOL, COL_CLASSE, COL_SIEGE,
    COL_REPAS, COL_PMR, COL_BAGAGES, COL_PRIX, COL_STATUT,
    NB_COLONNES
};

static int reservation_correspond(const Reservation *r, const Filtre *f)
{
    if (f == NULL)
        return 1;
    if (f->id > 0 && r->id != f->id)
        return 0;
    if (f->passager[0] && !egal_ci(r->passager, f->passager))
        return 0;
    if (f->vol[0] && !egal_ci(r->vol, f->vol))
        return 0;
    if (f->statut[0] && !egal_ci(r->statut, f->statut))
        return 0;
    return 1;
}

void afficher_reservations(GtkWidget *treeview, const char *fichier,
                           const Filtre *filtre)
{
    static const char *titres[NB_COLONNES] = {
        "N° res.", "ID passager", "ID vol", "Classe", "Siège",
        "Repas", "PMR", "Bagages", "Prix (DT)", "Statut"
    };
    GtkTreeView *tv = GTK_TREE_VIEW(treeview);
    GtkListStore *store;
    GtkTreeIter iter;
    FILE *f;
    char ligne[MAX_LIGNE];
    Reservation r;
    int i;

    /* 1) Creer les colonnes une seule fois (on retire celles de Glade) */
    if (gtk_tree_view_get_model(tv) == NULL ||
        gtk_tree_view_get_column(tv, NB_COLONNES - 1) == NULL) {
        GtkTreeViewColumn *col;
        while ((col = gtk_tree_view_get_column(tv, 0)) != NULL)
            gtk_tree_view_remove_column(tv, col);

        for (i = 0; i < NB_COLONNES; i++) {
            GtkCellRenderer *rend = gtk_cell_renderer_text_new();
            col = gtk_tree_view_column_new_with_attributes(
                      titres[i], rend, "text", i, NULL);
            gtk_tree_view_column_set_resizable(col, TRUE);
            gtk_tree_view_append_column(tv, col);
        }
    }

    /* 2) Remplir le modele */
    store = gtk_list_store_new(NB_COLONNES,
                G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                G_TYPE_STRING, G_TYPE_STRING);

    f = fopen(fichier, "r");
    if (f != NULL) {
        while (fgets(ligne, sizeof ligne, f)) {
            char s_id[16], s_siege[16], s_pmr[8], s_bag[16], s_prix[32];

            if (!ligne_vers_reservation(ligne, &r))
                continue;
            if (!reservation_correspond(&r, filtre))
                continue;

            snprintf(s_id, sizeof s_id, "%d", r.id);
            snprintf(s_siege, sizeof s_siege, "%d%s", r.siege_num, r.siege_lettre);
            snprintf(s_pmr, sizeof s_pmr, "%s", r.pmr ? "Oui" : "Non");
            snprintf(s_bag, sizeof s_bag, "%d", r.bagages);
            snprintf(s_prix, sizeof s_prix, "%.2f", r.prix);

            gtk_list_store_append(store, &iter);
            gtk_list_store_set(store, &iter,
                COL_ID, s_id,
                COL_PASSAGER, r.passager,
                COL_VOL, r.vol,
                COL_CLASSE, classe_vers_texte(r.classe),
                COL_SIEGE, s_siege,
                COL_REPAS, r.repas,
                COL_PMR, s_pmr,
                COL_BAGAGES, s_bag,
                COL_PRIX, s_prix,
                COL_STATUT, r.statut,
                -1);
        }
        fclose(f);
    }

    gtk_tree_view_set_model(tv, GTK_TREE_MODEL(store));
    g_object_unref(store);
}

/* Retourne l'id de la ligne selectionnee, ou -1 si aucune. */
int id_reservation_selectionnee(GtkWidget *treeview)
{
    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(treeview));
    GtkTreeModel *model;
    GtkTreeIter iter;
    gchar *txt = NULL;
    int id = -1;

    if (gtk_tree_selection_get_selected(sel, &model, &iter)) {
        gtk_tree_model_get(model, &iter, COL_ID, &txt, -1);
        if (txt) {
            id = atoi(txt);
            g_free(txt);
        }
    }
    return id;
}


/* ---------- OPTION 2 : statistiques d'un vol ---------- */
int stats_vol(const char *fichier, const char *id_vol, StatsVol *s)
{
    FILE *f = fopen(fichier, "r");
    char ligne[MAX_LIGNE];
    Reservation r;

    memset(s, 0, sizeof *s);
    if (f == NULL)
        return RES_ERREUR;

    while (fgets(ligne, sizeof ligne, f)) {
        if (!ligne_vers_reservation(ligne, &r) || !egal_ci(r.vol, id_vol))
            continue;

        if (egal_ci(r.statut, "Annulee") || egal_ci(r.statut, "Annulée")) {
            s->nb_annulees++;
            continue;
        }
        s->nb_reservations++;
        if (r.classe == CLASSE_AFFAIRES)      s->nb_aff++;
        else if (r.classe == CLASSE_PREMIERE) s->nb_prem++;
        else                                  s->nb_eco++;
        if (r.pmr)
            s->nb_pmr++;
        s->nb_bagages += r.bagages;
        s->chiffre_affaires += r.prix;
    }
    fclose(f);
    return RES_OK;
}

/* ###################################################################### */
/* #  PARTIE 2 : CALLBACKS GLADE                                        # */
/* ###################################################################### */
#ifdef HAVE_CONFIG_H
#endif
/* Nombre de jours avant le depart utilise pour le remboursement
   (a remplacer par la vraie difference de dates du vol). */
#define JOURS_AVANT_DEPART_DEFAUT 15

static char passager_connecte[50] = "";

void definir_passager_connecte(const char *nom)
{
    strncpy(passager_connecte, nom, sizeof passager_connecte - 1);
    passager_connecte[sizeof passager_connecte - 1] = '\0';
}

/* ================================================================== */
/*  Outils GTK 2                                                       */
/* ================================================================== */
static void message(GtkWidget *w, GtkMessageType type, const char *texte)
{
    GtkWidget *dlg = gtk_message_dialog_new(
        GTK_WINDOW(gtk_widget_get_toplevel(w)), GTK_DIALOG_MODAL,
        type, GTK_BUTTONS_OK, "%s", texte);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

static int confirmer(GtkWidget *w, const char *texte)
{
    GtkWidget *dlg = gtk_message_dialog_new(
        GTK_WINDOW(gtk_widget_get_toplevel(w)), GTK_DIALOG_MODAL,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", texte);
    int rep = gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
    return rep == GTK_RESPONSE_YES;
}

/* Vide un GtkComboBox "texte" puis le remplit. */
static void remplir_combo(GtkWidget *combo, const char *items[], int n)
{
    GtkComboBox *cb = GTK_COMBO_BOX(combo);
    GtkTreeModel *m = gtk_combo_box_get_model(cb);
    int i;

    while (gtk_tree_model_iter_n_children(m, NULL) > 0)
        gtk_combo_box_remove_text(cb, 0);
    for (i = 0; i < n; i++)
        gtk_combo_box_append_text(cb, items[i]);
}

/* Texte actif d'un combo (GtkComboBox ou GtkComboBoxEntry). */
static void combo_texte(GtkWidget *combo, char *dest, size_t taille)
{
    gchar *t = gtk_combo_box_get_active_text(GTK_COMBO_BOX(combo));

    if (t != NULL) {
        strncpy(dest, t, taille - 1);
        dest[taille - 1] = '\0';
        g_free(t);
    } else {
        dest[0] = '\0';
    }
}

/* Selectionne dans un combo l'element qui a ce texte. */
static void combo_selectionner(GtkWidget *combo, const char *texte)
{
    GtkComboBox *cb = GTK_COMBO_BOX(combo);
    GtkTreeModel *m = gtk_combo_box_get_model(cb);
    GtkTreeIter it;
    int i = 0;
    gboolean ok = gtk_tree_model_get_iter_first(m, &it);

    while (ok) {
        gchar *s = NULL;
        int egal;
        gtk_tree_model_get(m, &it, 0, &s, -1);
        egal = (s != NULL && strcmp(s, texte) == 0);
        g_free(s);
        if (egal) {
            gtk_combo_box_set_active(cb, i);
            return;
        }
        i++;
        ok = gtk_tree_model_iter_next(m, &it);
    }
    if (GTK_IS_COMBO_BOX_ENTRY(combo))
        gtk_entry_set_text(GTK_ENTRY(GTK_BIN(combo)->child), texte);
    else
        gtk_combo_box_set_active(cb, -1);
}

/* ================================================================== */
/*  Initialisation                                                     */
/* ================================================================== */
void remplir_combos_admin(GtkWidget *fenetre)
{
    /* ID passager / ID vol : remplacez par les vrais identifiants de vos
       modules Passagers et Vols (ou lisez-les depuis leurs fichiers). */
    static const char *passagers[] = { "P001", "P002", "P003", "P004" };
    static const char *vols[]      = { "V101", "V202", "V303", "V404" };
    static const char *lettres[]   = { "A", "B", "C", "D", "E", "F" };
    static const char *repas[]     = { "Standard", "Vegetarien",
                                       "Sans gluten", "Aucun" };
    static const char *statuts[]   = { "Confirmee", "En attente", "Annulee" };

    remplir_combo(lookup_widget(fenetre, "combo_res_passager"), passagers, 4);
    remplir_combo(lookup_widget(fenetre, "combo_res_vol"), vols, 4);
    remplir_combo(lookup_widget(fenetre, "combo_siege_lettre"), lettres, 6);
    remplir_combo(lookup_widget(fenetre, "combo_res_repas"), repas, 4);
    remplir_combo(lookup_widget(fenetre, "combo_res_statut"), statuts, 3);
    remplir_combo(lookup_widget(fenetre, "combo_rech_statut"), statuts, 3);
}

void remplir_combos_passager(GtkWidget *fenetre)
{
    static const char *lettres[] = { "A", "B", "C", "D", "E", "F" };

    remplir_combo(lookup_widget(fenetre, "combo_new_lettre"), lettres, 6);
}

void rafraichir_admin(GtkWidget *fenetre)
{
    afficher_reservations(lookup_widget(fenetre, "treeview_res_admin"),
                          FICHIER_RESERVATIONS, NULL);
}

void rafraichir_passager(GtkWidget *fenetre)
{
    Filtre f;

    memset(&f, 0, sizeof f);
    strncpy(f.passager, passager_connecte, sizeof f.passager - 1);
    afficher_reservations(lookup_widget(fenetre, "treeview_mes_res"),
                          FICHIER_RESERVATIONS, &f);
}

/* ================================================================== */
/*  ESPACE ADMINISTRATEUR                                              */
/* ================================================================== */

/* Lit la fiche reservation. Retourne 1 si valide, 0 sinon. */
static int lire_formulaire_admin(GtkWidget *w, Reservation *r)
{
    memset(r, 0, sizeof *r);

    r->id = atoi(gtk_entry_get_text(
                GTK_ENTRY(lookup_widget(w, "entry_res_id"))));
    combo_texte(lookup_widget(w, "combo_res_passager"),
                r->passager, sizeof r->passager);
    combo_texte(lookup_widget(w, "combo_res_vol"), r->vol, sizeof r->vol);

    if (gtk_toggle_button_get_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_aff"))))
        r->classe = CLASSE_AFFAIRES;
    else if (gtk_toggle_button_get_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_prem"))))
        r->classe = CLASSE_PREMIERE;
    else
        r->classe = CLASSE_ECONOMIQUE;

    r->siege_num = gtk_spin_button_get_value_as_int(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_siege_num")));
    combo_texte(lookup_widget(w, "combo_siege_lettre"),
                r->siege_lettre, sizeof r->siege_lettre);
    combo_texte(lookup_widget(w, "combo_res_repas"),
                r->repas, sizeof r->repas);
    r->pmr = gtk_toggle_button_get_active(
        GTK_TOGGLE_BUTTON(lookup_widget(w, "check_pmr")));
    r->bagages = gtk_spin_button_get_value_as_int(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_bagages")));
    combo_texte(lookup_widget(w, "combo_res_statut"),
                r->statut, sizeof r->statut);

    r->prix = calculer_prix(r->classe, r->bagages, r->pmr);

    if (r->passager[0] == '\0' || r->vol[0] == '\0' ||
        r->siege_lettre[0] == '\0' || r->statut[0] == '\0') {
        message(w, GTK_MESSAGE_WARNING,
                "Veuillez remplir : ID passager, ID vol, lettre du siège et statut.");
        return 0;
    }
    return 1;
}

static void vider_formulaire_admin(GtkWidget *w)
{
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_res_id")), "");
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_res_prix")), "");
    gtk_toggle_button_set_active(
        GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_eco")), TRUE);
    gtk_spin_button_set_value(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_siege_num")), 1);
    gtk_spin_button_set_value(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_bagages")), 0);
    gtk_toggle_button_set_active(
        GTK_TOGGLE_BUTTON(lookup_widget(w, "check_pmr")), FALSE);
    gtk_combo_box_set_active(
        GTK_COMBO_BOX(lookup_widget(w, "combo_res_vol")), -1);
    gtk_combo_box_set_active(
        GTK_COMBO_BOX(lookup_widget(w, "combo_siege_lettre")), -1);
    gtk_combo_box_set_active(
        GTK_COMBO_BOX(lookup_widget(w, "combo_res_repas")), -1);
    gtk_combo_box_set_active(
        GTK_COMBO_BOX(lookup_widget(w, "combo_res_statut")), -1);
}

static void afficher_prix(GtkWidget *w, float prix)
{
    char buf[32];

    snprintf(buf, sizeof buf, "%.2f", prix);
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_res_prix")), buf);
}

/* ---------- Rechercher ---------- */
void on_btn_rechercher_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Filtre f;

    memset(&f, 0, sizeof f);
    f.id = atoi(gtk_entry_get_text(
                GTK_ENTRY(lookup_widget(w, "entry_rech_id"))));
    strncpy(f.passager, gtk_entry_get_text(
                GTK_ENTRY(lookup_widget(w, "entry_rech_passager"))),
            sizeof f.passager - 1);
    strncpy(f.vol, gtk_entry_get_text(
                GTK_ENTRY(lookup_widget(w, "entry_rech_vol"))),
            sizeof f.vol - 1);
    combo_texte(lookup_widget(w, "combo_rech_statut"),
                f.statut, sizeof f.statut);

    afficher_reservations(lookup_widget(w, "treeview_res_admin"),
                          FICHIER_RESERVATIONS, &f);
}

/* ---------- Reinitialiser ---------- */
void on_btn_reinit_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);

    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_rech_id")), "");
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_rech_passager")), "");
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_rech_vol")), "");
    gtk_combo_box_set_active(
        GTK_COMBO_BOX(lookup_widget(w, "combo_rech_statut")), -1);
    rafraichir_admin(w);
}

/* ---------- Ajouter ---------- */
void on_btn_ajouter_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Reservation r;
    int rc;

    if (!lire_formulaire_admin(w, &r))
        return;

    r.id = 0;   /* identifiant genere automatiquement */
    rc = ajouter_reservation(FICHIER_RESERVATIONS, r);

    if (rc == RES_OK) {
        message(w, GTK_MESSAGE_INFO, "Réservation ajoutée avec succès.");
        vider_formulaire_admin(w);
        rafraichir_admin(w);
    } else if (rc == RES_SIEGE_PRIS) {
        message(w, GTK_MESSAGE_WARNING, "Ce siège est déjà occupé sur ce vol.");
    } else {
        message(w, GTK_MESSAGE_ERROR, "Erreur lors de l'ajout.");
    }
}

/* ---------- Modifier ---------- */
void on_btn_modifier_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Reservation r;
    int rc;

    if (!lire_formulaire_admin(w, &r))
        return;
    if (r.id <= 0) {
        message(w, GTK_MESSAGE_WARNING,
                "Sélectionnez d'abord une réservation dans le tableau.");
        return;
    }

    rc = modifier_reservation(FICHIER_RESERVATIONS, r.id, r);
    if (rc == RES_OK) {
        afficher_prix(w, r.prix);
        message(w, GTK_MESSAGE_INFO, "Réservation modifiée.");
        rafraichir_admin(w);
    } else if (rc == RES_SIEGE_PRIS) {
        message(w, GTK_MESSAGE_WARNING, "Ce siège est déjà occupé sur ce vol.");
    } else if (rc == RES_INTROUVABLE) {
        message(w, GTK_MESSAGE_WARNING, "Réservation introuvable.");
    } else {
        message(w, GTK_MESSAGE_ERROR, "Erreur lors de la modification.");
    }
}

/* ---------- Supprimer ---------- */
void on_btn_supprimer_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    int id = atoi(gtk_entry_get_text(
                GTK_ENTRY(lookup_widget(w, "entry_res_id"))));

    if (id <= 0) {
        message(w, GTK_MESSAGE_WARNING,
                "Sélectionnez d'abord une réservation dans le tableau.");
        return;
    }
    if (!confirmer(w, "Supprimer définitivement cette réservation ?"))
        return;

    if (supprimer_reservation(FICHIER_RESERVATIONS, id) == RES_OK) {
        vider_formulaire_admin(w);
        rafraichir_admin(w);
    } else {
        message(w, GTK_MESSAGE_ERROR, "Suppression impossible.");
    }
}

/* ---------- Calculer le prix ---------- */
void on_btn_calc_prix_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    int classe, bag, pmr;

    if (gtk_toggle_button_get_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_aff"))))
        classe = CLASSE_AFFAIRES;
    else if (gtk_toggle_button_get_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_prem"))))
        classe = CLASSE_PREMIERE;
    else
        classe = CLASSE_ECONOMIQUE;

    bag = gtk_spin_button_get_value_as_int(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_bagages")));
    pmr = gtk_toggle_button_get_active(
        GTK_TOGGLE_BUTTON(lookup_widget(w, "check_pmr")));

    afficher_prix(w, calculer_prix(classe, bag, pmr));
}

/* ---------- OPTION 2 : bouton "Statistiques du vol" ---------- */
void on_btn_stats_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    GtkWidget *lbl = lookup_widget(w, "label_stats");
    char vol[30], txt[400];
    StatsVol s;

    combo_texte(lookup_widget(w, "combo_res_vol"), vol, sizeof vol);
    if (vol[0] == '\0') {
        message(w, GTK_MESSAGE_WARNING,
                "Choisissez d'abord un ID vol dans la fiche réservation.");
        return;
    }
    if (stats_vol(FICHIER_RESERVATIONS, vol, &s) != RES_OK) {
        gtk_label_set_text(GTK_LABEL(lbl), "Aucune réservation enregistrée.");
        return;
    }

    snprintf(txt, sizeof txt,
             "Vol %s\n"
             "Réservations actives : %d  (Éco %d / Aff %d / 1ère %d)\n"
             "Annulées : %d   PMR : %d   Bagages supp. : %d\n"
             "Chiffre d'affaires : %.2f DT",
             vol, s.nb_reservations, s.nb_eco, s.nb_aff, s.nb_prem,
             s.nb_annulees, s.nb_pmr, s.nb_bagages, s.chiffre_affaires);
    gtk_label_set_text(GTK_LABEL(lbl), txt);
}

/* ---------- Clic sur une ligne : remplit la fiche ---------- */
void on_treeview_res_admin_row_activated(GtkTreeView *treeview,
                                         GtkTreePath *path,
                                         GtkTreeViewColumn *column,
                                         gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(treeview);
    Reservation r;
    char buf[32];
    int id = id_reservation_selectionnee(w);

    if (id <= 0 || chercher_reservation(FICHIER_RESERVATIONS, id, &r) != RES_OK)
        return;

    snprintf(buf, sizeof buf, "%d", r.id);
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_res_id")), buf);
    combo_selectionner(lookup_widget(w, "combo_res_passager"), r.passager);
    combo_selectionner(lookup_widget(w, "combo_res_vol"), r.vol);

    if (r.classe == CLASSE_AFFAIRES)
        gtk_toggle_button_set_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_aff")), TRUE);
    else if (r.classe == CLASSE_PREMIERE)
        gtk_toggle_button_set_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_prem")), TRUE);
    else
        gtk_toggle_button_set_active(
            GTK_TOGGLE_BUTTON(lookup_widget(w, "radio_eco")), TRUE);

    gtk_spin_button_set_value(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_siege_num")), r.siege_num);
    combo_selectionner(lookup_widget(w, "combo_siege_lettre"), r.siege_lettre);
    combo_selectionner(lookup_widget(w, "combo_res_repas"), r.repas);
    gtk_toggle_button_set_active(
        GTK_TOGGLE_BUTTON(lookup_widget(w, "check_pmr")), r.pmr);
    gtk_spin_button_set_value(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_bagages")), r.bagages);
    combo_selectionner(lookup_widget(w, "combo_res_statut"), r.statut);
    afficher_prix(w, r.prix);
}

/* ================================================================== */
/*  ESPACE PASSAGER                                                    */
/* ================================================================== */

/* ---------- Modifier le siege ---------- */
void on_btn_modifier_siege_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    char lettre[4];
    int num, rc;
    int id = id_reservation_selectionnee(lookup_widget(w, "treeview_mes_res"));

    if (id <= 0) {
        message(w, GTK_MESSAGE_WARNING, "Sélectionnez une réservation.");
        return;
    }
    num = gtk_spin_button_get_value_as_int(
        GTK_SPIN_BUTTON(lookup_widget(w, "spin_new_siege")));
    combo_texte(lookup_widget(w, "combo_new_lettre"), lettre, sizeof lettre);
    if (lettre[0] == '\0') {
        message(w, GTK_MESSAGE_WARNING, "Choisissez la lettre du siège.");
        return;
    }

    rc = modifier_siege(FICHIER_RESERVATIONS, id, num, lettre);
    if (rc == RES_OK) {
        message(w, GTK_MESSAGE_INFO, "Siège modifié.");
        rafraichir_passager(w);
    } else if (rc == RES_SIEGE_PRIS) {
        message(w, GTK_MESSAGE_WARNING, "Ce siège est déjà occupé.");
    } else {
        message(w, GTK_MESSAGE_ERROR, "Modification impossible.");
    }
}

/* ---------- Calculer le remboursement ---------- */
void on_btn_calc_remb_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    Reservation r;
    char buf[32];
    float remb;
    int id = id_reservation_selectionnee(lookup_widget(w, "treeview_mes_res"));

    if (id <= 0 ||
        chercher_reservation(FICHIER_RESERVATIONS, id, &r) != RES_OK) {
        message(w, GTK_MESSAGE_WARNING, "Sélectionnez une réservation.");
        return;
    }

    if (strcmp(r.statut, "Annulee") == 0)
        remb = 0.0f;
    else
        remb = calculer_remboursement(r.prix, JOURS_AVANT_DEPART_DEFAUT);

    snprintf(buf, sizeof buf, "%.2f", remb);
    gtk_entry_set_text(GTK_ENTRY(lookup_widget(w, "entry_remboursement")), buf);
}

/* ---------- Annuler la reservation ---------- */
void on_btn_annuler_res_clicked(GtkButton *button, gpointer user_data)
{
    GtkWidget *w = GTK_WIDGET(button);
    int id = id_reservation_selectionnee(lookup_widget(w, "treeview_mes_res"));

    if (id <= 0) {
        message(w, GTK_MESSAGE_WARNING, "Sélectionnez une réservation.");
        return;
    }
    if (!confirmer(w, "Voulez-vous vraiment annuler cette réservation ?"))
        return;

    if (annuler_reservation(FICHIER_RESERVATIONS, id) == RES_OK) {
        message(w, GTK_MESSAGE_INFO, "Réservation annulée.");
        rafraichir_passager(w);
    } else {
        message(w, GTK_MESSAGE_ERROR, "Annulation impossible.");
    }
}
