#ifndef CALLBACKS_H
#define CALLBACKS_H

/* =====================================================================
 *  callbacks.h  -  Module RESERVATIONS (Carthage Airways)
 *  A placer dans :  <votre_projet>/src/callbacks.h
 * ===================================================================== */

#include <gtk/gtk.h>


/* ------------------------------------------------------------------ */
/*  Constantes                                                         */
/* ------------------------------------------------------------------ */
#define FICHIER_RESERVATIONS "reservations.txt"
#define FICHIER_TEMP         "reservations.tmp"

#define TARIF_ECONOMIQUE   150.0f   /* DT */
#define TARIF_AFFAIRES     350.0f   /* DT */
#define TARIF_PREMIERE     600.0f   /* DT */
#define PRIX_BAGAGE_SUPP    30.0f   /* DT par bagage supplementaire */

#define CLASSE_ECONOMIQUE  0
#define CLASSE_AFFAIRES    1
#define CLASSE_PREMIERE    2

#define MAX_LIGNE 512

/* Codes de retour */
#define RES_OK            1
#define RES_ERREUR        0
#define RES_INTROUVABLE  -1
#define RES_SIEGE_PRIS   -2

/* ------------------------------------------------------------------ */
/*  Structures                                                         */
/* ------------------------------------------------------------------ */
typedef struct {
    int   id;                 /* N° reservation                       */
    char  passager[50];       /* ID passager (ex. P001)               */
    char  vol[30];            /* ID vol (ex. V101)                    */
    int   classe;             /* 0 = Economique, 1 = Affaires, 2 = Premiere */
    int   siege_num;          /* numero de rangee (spin button)       */
    char  siege_lettre[4];    /* lettre du siege (A, B, C ...)        */
    char  repas[30];          /* type de repas                        */
    int   pmr;                /* assistance PMR : 0 / 1               */
    int   bagages;            /* bagages supplementaires              */
    float prix;               /* prix total en DT                     */
    char  statut[20];         /* Confirmee, En attente, Annulee       */
} Reservation;

/* Criteres de recherche (champ vide ou id = 0  => critere ignore) */
typedef struct {
    int  id;
    char passager[50];
    char vol[30];
    char statut[20];
} Filtre;

/* Statistiques d'un vol (OPTION 2) */
typedef struct {
    int   nb_reservations;   /* reservations non annulees          */
    int   nb_annulees;       /* reservations annulees              */
    int   nb_eco, nb_aff, nb_prem;
    int   nb_pmr;            /* assistances PMR                    */
    int   nb_bagages;        /* bagages supplementaires au total   */
    float chiffre_affaires;  /* somme des prix (hors annulees), DT */
} StatsVol;

/* ------------------------------------------------------------------ */
/*  CRUD sur le fichier                                                */
/* ------------------------------------------------------------------ */
int  generer_id_reservation(const char *fichier);
int  ajouter_reservation(const char *fichier, Reservation r);
int  modifier_reservation(const char *fichier, int id, Reservation nouv);
int  supprimer_reservation(const char *fichier, int id);
int  chercher_reservation(const char *fichier, int id, Reservation *r);

/* ------------------------------------------------------------------ */
/*  Regles metier                                                      */
/* ------------------------------------------------------------------ */
int   siege_occupe(const char *fichier, const char *vol, int num,
                   const char *lettre, int id_exclu);
float calculer_prix(int classe, int bagages, int pmr);
float calculer_remboursement(float prix_paye, int jours_avant_depart);
int   stats_vol(const char *fichier, const char *id_vol, StatsVol *s);
int   modifier_siege(const char *fichier, int id, int num, const char *lettre);
int   annuler_reservation(const char *fichier, int id);

/* ------------------------------------------------------------------ */
/*  Outils de conversion                                               */
/* ------------------------------------------------------------------ */
const char *classe_vers_texte(int classe);
int         texte_vers_classe(const char *texte);

/* ------------------------------------------------------------------ */
/*  Affichage GTK (GtkTreeView)                                        */
/* ------------------------------------------------------------------ */
void afficher_reservations(GtkWidget *treeview, const char *fichier,
                           const Filtre *filtre);
int  id_reservation_selectionnee(GtkWidget *treeview);


/* =====================================================================
 *  CALLBACKS GLADE (signaux des deux fenetres)
 * ===================================================================== */


/* ---------- Fonctions d'initialisation (appelees depuis main) ---------- */
void definir_passager_connecte(const char *nom);
void remplir_combos_admin(GtkWidget *fenetre);
void remplir_combos_passager(GtkWidget *fenetre);
void rafraichir_admin(GtkWidget *fenetre);
void rafraichir_passager(GtkWidget *fenetre);

/* ---------- Espace administrateur : onglet Reservations ---------- */
void on_btn_rechercher_clicked(GtkButton *button, gpointer user_data);
void on_btn_reinit_clicked(GtkButton *button, gpointer user_data);
void on_btn_ajouter_clicked(GtkButton *button, gpointer user_data);
void on_btn_modifier_clicked(GtkButton *button, gpointer user_data);
void on_btn_supprimer_clicked(GtkButton *button, gpointer user_data);
void on_btn_calc_prix_clicked(GtkButton *button, gpointer user_data);
void on_btn_stats_clicked(GtkButton *button, gpointer user_data);   /* OPTION 2 */
void on_treeview_res_admin_row_activated(GtkTreeView *treeview,
                                         GtkTreePath *path,
                                         GtkTreeViewColumn *column,
                                         gpointer user_data);

/* ---------- Espace passager : onglet Mes reservations ---------- */
void on_btn_modifier_siege_clicked(GtkButton *button, gpointer user_data);
void on_btn_calc_remb_clicked(GtkButton *button, gpointer user_data);
void on_btn_annuler_res_clicked(GtkButton *button, gpointer user_data);


#endif /* CALLBACKS_H */
