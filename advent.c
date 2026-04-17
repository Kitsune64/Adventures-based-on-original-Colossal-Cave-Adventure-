/*
Title: Adventures (Colossal Cave Adventure)
Translated in C language and commented in French by Kitsune64 (using AI help). 

I leave this code as is. This code is published under Creative Commons Zero 1.0 Universal (Public Domain) in April 2026. 
So there is no need to mention my contribution for any usage, modification, or future distribution.

See <https://creativecommons.org/publicdomain/zero/1.0/> for more details about CC0 (Creative Commons Zero). 

I just recommend leaving at least this single line out of respect for the original developers of the game:
Based on the original Crowther and Woods PDP-10 FORTRAN source code of the Colossal Cave Adventure (350 points version).

Technical notes:

List of files: 
advent.c	The Game Engine of Adventures.
adven.txt	The Game Database based on the original file "advent.dat" unmodified (I just renamed the extension to *.txt).

Tested on Linux with the GCC compiler (Debian 14.2.0-19) 14.2.0.
Compiling the game: gcc advent.c -o advent
Launching: Launch the game with "./advent" command (adven.txt must be in the same directory as the game engine).

Note about my own test:
I'm not sure if the game is completely playable for now because I haven 't finished it to the "good" ending. 
For now, it seems to work after a few bugs I encountered and solved. 
I encountered for example: Bird, snake, dwarf (I think about the dwarf) ... And some other stuff (bottle, axe, lamp...).
*/

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <time.h>

// Initialisation des tailles (Constantes ou variables globales)
#define LINES_SIZE 11000 // Textes (descriptions, messages)
#define VOC_SIZE 350     // Vocabulaire (parser) NORTH, SOUTH, TAKE, DROP, LAMP, KEY
#define TRV_SIZE 1000    // Déplacements (graphe du monde)
#define ABB_SIZE 3000	 // Abréviations / états de visite

int linsiz = LINES_SIZE; // Nombre de lignes de texte
int trvsiz = TRV_SIZE;	 // Nombre de règles de déplacement

int locsiz = 150;		 // Nombre de lieux
int vrbsiz = 35;		 // Nombre de verbes
int rtxsiz = 205;		 // Messages courts indexés (RTEXT)
int clsmax = 12;		 // Nombre de classes grammaticales de mots
int hntsiz = 20;		 // Indices (hints)
int magsiz = 35;		 // Messages / événements spéciaux

/* FORTRAN IV: COMMON SECTION */

/* COMMON /TXTCOM/ RTEXT,LINES */
int rtext[206];
uint64_t lines[LINES_SIZE]={0};


/* COMMON /BLKCOM/ BLKLIN */
bool blklin;


/* COMMON /VOCCOM/ KTAB,ATAB,TABSIZ */
int ktab[VOC_SIZE];    // Increased from 300
uint64_t atab[VOC_SIZE]; // Increased from 300
int tabsiz = 0;
int tabsiz_limit = VOC_SIZE;

/* COMMON /PLACOM/ ATLOC,LINK,PLACE,FIXED,HOLDNG */
int atloc[301];  // Premier objet à cet endroit (Location -> Object)
int link[301];   // Objet suivant au même endroit (Liste chaînée d'objets)
int place[201];  // Où se trouve l'objet (Object -> Location)
int fixed[201];  // Si l'objet est fixe (ex: un rocher, -1) ou déplaçable
int holdng;      // Nombre d'objets portés par le joueur


/* COMMON /MTXCOM/ MTEXT */
int mtext[36]; // La taille habituelle dans ce bloc est de 35


/* COMMON /PTXCOM/ PTEXT */
int ptext[101]; // Descriptions des objets

/* COMMON /ABBCOM/ ABB */
int abb[ABB_SIZE]; 

/* COMMON /WIZCOM/ WKDAY,WKEND,HOLID,HBEGIN,HEND,HNAME,
SHORT,MAGIC,MAGNM,LATNCY,SAVED,SAVET,SETUP */
int wkday=0;    // Heures d'accès en semaine
int wkend=0;    // Heures d'accès le week-end
int holid=0;    // Flag pour les jours fériés

/* HBEGIN et HEND sont utilisés avec des calculs de fractions de jours
   dans DATIME et MAINT, d'où l'utilisation de floats. */
float hbegin = 0.0;
float hend   = 0.0;

/* HNAME stockait 20 caractères (4 mots de 5 caractères). 
   Un tableau de char est beaucoup plus simple à manipuler en C. */
char hname[21] = "                    "; 

int short_game = 50;   // Ancien 'SHORT' : nombre de tours avant fin de démo 50 ou 30

/* MAGIC stockait le "mot magique" sous forme d'entier (Hollerith).
   On le transforme en chaîne pour strcmp. */
char magic_word[10] = "MAGIC"; 

int magnm  = 0;        // Code secret du Wizard
int latncy = 45;       // Seuil de latence (souvent 45)
int saved  = 0;        // 0 si non sauvegardé, sinon timestamp
int savet  = 0;        // Heure de sauvegarde
int setup  = 0;        // État de l'initialisation

// ==========================================================
// Autres tableaux issus de DIMENSION (non présents dans COMMON)
// ==========================================================
int travel[TRV_SIZE];

int ltext[151];
int stext[151];
int key[151];
int cond[151];
int prop[201];
int plac[101];  // Emplacement initial chargé du fichier
int fixd[101];  // État fixe initial chargé du fichier


int actspk[35];

int ctext[13];
int cval[13];

int hintlc[21];
bool hinted[21];    

// Déclaré dans LOGICAL et DIMENSION
// Attention : le FORTRAN est "column-major", le C est "row-major". 
// S'il y a des boucles imbriquées pour lire ce tableau, il faudra peut-être inverser les index en [4][20].
int hints[21][5];

int tk[20];
bool dseen[6];	// Déclaré dans LOGICAL et DIMENSION
int dloc[6];
int odloc[6];

int loc=0;		//Variable de Position du joueur

// ==========================================================
// Variables d'état (Flags logiques)
// ==========================================================
bool wzdark;  // Le lieu quitté était-il sombre ?
bool lmwarn;  // A-t-il été averti que la lampe faiblit ?
bool closng;  // Est-ce bientôt l'heure de la fermeture ?
bool panic;   // A-t-il réalisé qu'il est coincé dans la grotte ?
bool closed;  // La grotte est-elle complètement fermée ?
bool gaveup;  // A-t-il quitté via la commande "QUIT" ?
bool scorng;  // Indique si l'on traite la commande "SCORE"
bool demo;    // Est-ce une partie de démonstration ?
bool yea;     // Réponse aléatoire Oui/Non

/* AUTRES VARIABLES */
int score=0;
int mxscor=0;

/* Structure Globale d'objets du jeu */
struct {
    int keys;
    int lamp;
    int grate;
    int cage;
    int rod;
    int rod2;
    int steps;
    int bird;
    int door;
    int pillow;
    int snake;
    int fissur;
    int tablet;
    int clam;
    int oyster;
    int magzin;
    int dwarf;
    int knife;
    int food;
    int bottle;
    int water;
    int oil;
    int plant;
    int plant2;
    int axe;
    int mirror;
    int dragon;
    int chasm;
    int troll;
    int troll2;
    int bear;
    int messag;
    int vend;
    int batter;
    int nugget;
    int coins;
    int chest;
    int eggs;
    int tridnt;
    int vase;
    int emrald;
    int pyram;
    int pearl;
    int rug;
    int chain;
    int spices;
    int back;
    int look;
    int cave;
    int null;
    int entrnc;
    int dprssn;
    int say;
    int lock;
    int throw;
    int find;
    int invent;
} gameObjet;

// ==========================================================
// Statement Functions (Fonctions d'instruction)
// ==========================================================

// TRUE si l'objet est porté par le joueur
bool toting(int obj) {
    return place[obj] == -1;
}

// TRUE si l'objet est ici (lieu actuel) ou porté
bool here(int obj) {
    return place[obj] == loc || toting(obj);
}

// TRUE si le joueur est à côté de l'objet (pour les objets fixes/doubles)
bool at(int obj) {
    return place[obj] == loc || fixed[obj] == loc;
}

// LIQ2, LIQ, LIQLOC : Gestion des liquides (Eau / Huile)
// PBOTL est calculé à partir de la propriété de la bouteille
// Fonction auxiliaire pour calculer l'ID du liquide
int liq2(int pbotl) {
    return (1 - pbotl) * gameObjet.water + (pbotl / 2) * (gameObjet.water + gameObjet.oil);
}

// Retourne l'ID du liquide dans la bouteille (Eau ou Huile)
int liq(int dummy) {
    int p = prop[gameObjet.bottle];
    int val_max = (p > -1 - p) ? p : -1 - p; // MAX0(PROP, -1-PROP)
    return liq2(val_max);
}

// Retourne l'ID du liquide présent dans le lieu actuel (si existant)
int liqloc(int l) {
    int part1 = (cond[l] / 2 * 2 % 8 - 5);
    int part2 = (cond[l] / 4 % 2);
    return liq2(part1 * part2 + 1);
}

// TRUE si le bit N est défini dans COND(L)
bool bitset(int l, int n) {
    return (cond[l] & (1 << n)) != 0;
}

// TRUE si le lieu force un déplacement sans input
bool forced(int l) {
    return cond[l] == 2;
}

// TRUE si le lieu actuel est sombre
bool dark(int dummy) {
    // If bit 0 is NOT set, the room is dark. 
    // AND (Lamp is off OR Lamp is not here)
    return ((cond[loc] & 1) == 0) && (prop[gameObjet.lamp] == 0 || !here(gameObjet.lamp));
}

// TRUE selon une probabilité de N%
bool pct(int n) {
    return (rand() % 100) < n;
}

/* QUITTER ADVENTURE */
void ciao() {
    // Dans l'original, c'est ici qu'on fermait les fichiers de données
    exit(0); 
}

void bug(int num) {
    /*
     * LES CONDITIONS SUIVANTES SONT CONSIDÉRÉES COMME DES BUGS FATALS.
     * LES NUMÉROS < 20 SONT DÉTECTÉS LORS DE LA LECTURE DE LA BASE DE DONNÉES.
     * LES AUTRES SURVIENNENT À L'EXÉCUTION ("RUN TIME").
     * * 0    LIGNE DE MESSAGE > 70 CARACTÈRES
     * 1    LIGNE NULLE DANS LE MESSAGE
     * 2    TROP DE MOTS DANS LES MESSAGES
     * 3    TROP D'OPTIONS DE VOYAGE (TRAVEL)
     * 4    TROP DE MOTS DE VOCABULAIRE
     * 5    MOT DE VOCABULAIRE REQUIS NON TROUVÉ
     * 6    TROP DE MESSAGES RTEXT OU MTEXT
     * 7    TROP D'ASTUCES (HINTS)
     * 8    BIT DE CONDITION (COND) DÉFINI DEUX FOIS POUR UN LIEU
     * 9    NUMÉRO DE SECTION INVALIDE DANS LA BASE DE DONNÉES
     * 20   VOYAGE SPÉCIAL (500>L>300) DÉPASSE LA LISTE GOTO
     * 21   SORTIE DE LA TABLE DE VOCABULAIRE
     * 22   TYPE DE VOCABULAIRE (N/1000) PAS ENTRE 0 ET 3
     * 23   VERBE D'ACTION INTRANSITIF DÉPASSE LA LISTE GOTO
     * 24   VERBE D'ACTION TRANSITIF DÉPASSE LA LISTE GOTO
     * 25   ENTRÉE DE VOYAGE CONDITIONNEL SANS ALTERNATIVE
     * 26   LE LIEU N'A AUCUNE ENTRÉE DE VOYAGE
     * 27   LE NUMÉRO D'ASTUCE DÉPASSE LA LISTE GOTO
     * 28   MOIS INVALIDE RENVOYÉ PAR LA FONCTION DATE
     */

    printf("\n FATAL ERROR, SEE SOURCE CODE FOR INTERPRETATION.\n");
    printf(" PROBABLE CAUSE: ERRONEOUS INFO IN DATABASE.\n");
    printf(" ERROR CODE = %d\n\n", num);

    /* Arrêt du programme (équivalent du STOP FORTRAN) */
    exit(num);
}

//Fonction de lecture de mots
uint64_t read_a5_word(FILE *f) {
    uint64_t val = 0;
    char word[6] = "     ";
    int c, count = 0;

    // Saute les blancs ET les retours à la ligne
    while ((c = fgetc(f)) != EOF && isspace(c));

    while (c != EOF && !isspace(c) && count < 5) {
        word[count++] = (char)toupper(c);
        c = fgetc(f);
    }
    // Vide le reste si le mot est trop long
    while (c != EOF && !isspace(c)) c = fgetc(f);

    for (int i = 0; i < 5; i++) {
    	// packe les 5 lettres dans un entier 64 bits
        val = (val << 8) | (unsigned char)word[i];
    }
    return val;
}

void drop(int object, int where) {
    /* * Dans le code original, les variables sont partagées via un bloc COMMON.
     * On suppose que ces tableaux sont déclarés globalement ou passés en paramètres.
     */

    if (object > 100) {
        goto L1;
    }

    // Si PLACE(OBJECT) == -1, cela signifie que l'objet est porté par le joueur.
    // On décrémente le compteur d'objets portés (HOLDNG).
    if (place[object] == -1) {
        holdng = holdng - 1;
    }

    // On définit le nouvel emplacement de l'objet
    place[object] = where;
    goto L2;

L1:
    // Si l'ID est > 100, il s'agit de la partie fixe d'un objet (ex: une grille).
    fixed[object - 100] = where;

L2:
    // Si la destination est 0 (nulle part), on s'arrête ici.
    if (where <= 0) {
        return;
    }

    /* * Mise à jour de la liste chaînée (LIFO - Last In First Out) :
     * 1. L'objet pointe vers l'ancien premier objet de la pièce.
     * 2. L'objet devient le nouveau premier objet de la pièce.
     */
    link[object] = atloc[where];
    atloc[where] = object;
}

/*
 * Cherche un mot dans le dictionnaire du jeu.
 * @param word: La chaîne de caractères à chercher (ex: "LAMP")
 * @param type: Le type attendu (-1: n'importe lequel, 0: lieux, 1: objets, 2: verbes, 3: spécial)
 * @return: L'identifiant interne (KTAB) ou -1 si non trouvé.
 */
int vocab(const char *word, int type) {
    // 1. Convertir le mot en format "packé" (5 caractères max)
    // On doit reproduire exactement le format de ATAB chargé depuis le fichier.
    int64_t packed_word = 0;
    char temp[6] = "     "; // 5 espaces par défaut
    
    for (int i = 0; i < 5 && word[i] != '\0'; i++) {
        temp[i] = toupper((unsigned char)word[i]);
    }
    
    // On packe les 5 caractères dans un entier de 64 bits (similaire au PDP-10)
    // Note : On applique le XOR 'PHROG' car ATAB a été stocké sous cette forme !
    for (int i = 0; i < 5; i++) {
        packed_word = (packed_word << 8) | (uint8_t)temp[i];
    }
    
    // On applique le masque pour comparer avec les données "hachées"
    // Ajoutez ULL pour forcer le type non-signé 64 bits
	uint64_t hashed_word = (uint64_t)packed_word; 

    // 2. Parcourir le dictionnaire
    // TABSIZ est la taille du dictionnaire chargé (souvent 300)
	for (int n = 1; n <= tabsiz; n++) {
        if (atab[n] == hashed_word) {
            int val = ktab[n];
            
            // Au lieu de diviser par 1000, vérifions la catégorie
            // Dans beaucoup de versions : 
            // 0-299 = lieux, 300-999 = objets, 1000+ = verbes
            // OU BIEN le type est passé tel quel.
            
            if (type < 0) return val; // Recherche universelle
            
            // Si vous cherchez un objet (type 1)
            // Vérifiez si votre fichier de données met les objets entre 1 et 1000
            if (type == 1 && val < 1000) return val; 
            
            // Si vous cherchez un verbe (type 2)
            if (type == 2 && val >= 1000 && val < 3000) return (val % 1000);
            
            // Par défaut si le type correspond au préfixe
            if (val / 1000 == type) return val % 1000;
        }
    }

    return -1; // Mot non trouvé
}

void poof(void) {
    /* * WKDAY est défini en Octal dans le FORTRAN original ("00777400).
     * En C, les constantes octales commencent par un 0.
     * Cela représente un masque binaire des heures autorisées.
     */
    wkday = 00777400; 
    
    wkend  = 0;
    holid  = 0;
    hbegin = 0;
    hend   = -1; // -1 signifie souvent "pas de restriction"
    
    /* SHORT détermine le seuil pour passer en descriptions courtes */
    int short_limit = 30; 
    
    /* * MAGIC est le mot de passe pour le mode Wizard.
     * On utilise le même hachage que pour le vocabulaire.
     */
    int magic = vocab("DWARF", -1); 
    
    magnm  = 11111; // Nombre magique interne
    latncy = 90;    // Latence du terminal (en millisecondes ou cycles)
}

void print_packed_a5(uint64_t val) {
    /* On extrait chaque octet en décalant de 32, 24, 16, 8, puis 0 bits */
    for (int i = 4; i >= 0; i--) {
        unsigned char c = (unsigned char)((val >> (i * 8)) & 0xFF);
        
        /* On affiche tout sauf le caractère nul servant de padding */
        if (c != '\0') {
            putchar(c);
        }
    }
}

/* SUBROUTINE SPEAK(N) */
/* PRINT THE MESSAGE WHICH STARTS AT LINES(N). PRECEDE IT WITH A BLANK LINE */
/* UNLESS BLKLIN IS FALSE. */

void speak(int n) {
    if (n == 0) return;

    // Vérifie le marqueur de fin de message '>$<'
    if (lines[n + 1] == 0x3E243C) return;

    if (blklin) printf("\n");

    int current_line = n;
    while (current_line > 0) {
        // lines[current_line] contient l'index de fin du texte de cette ligne
        int end_index = (int)lines[current_line];
        
        // On affiche les mots de texte de current_line + 1 jusqu'à end_index
        for (int i = current_line + 1; i <= end_index; i++) {
            print_packed_a5(lines[i]);
        }
        printf("\n");
        
        // Le pointeur vers la ligne suivante (ou -1) est stocké juste après le texte
        int next_ptr = (int)lines[end_index + 1];
        
        // Si la valeur est négative (ex: -1), c'est fini
        if (next_ptr < 0) {
            break;
        }
        
        // Sinon, on passe à la ligne suivante
        current_line = next_ptr;
    }
}
void pspeak(int msg, int skip) {
    /* M récupère l'index de départ pour l'objet dans le tableau LINES */
    int m = ptext[msg];
    if (m == 0) return;

    if (skip < 0) {
        speak(m);
        return;
    }

    /* On saute les messages pour arriver au message d'état demandé */
    for (int i = 0; i < skip; i++) {
        int l = (int)lines[m];
        int next_m = (int)lines[l + 1];
        if (next_m < 0) {
            // S'il n'y a plus de message à sauter, on s'arrête
            return; 
        }
        m = next_m;
    }
    speak(m);
}
/* --- VARIABLES GLOBALES (Généralement dans un header ou en haut du fichier) --- */
/* Dans l'original, RTEXT contient les pointeurs vers les messages de la section 6 */

void rspeak(int i) {
    /* PRINT THE I-TH "RANDOM" MESSAGE (SECTION 6 OF DATABASE). */
    
    /* Si I est 0, on ne fait rien (convention Adventure pour "pas de message") */
    if (i != 0) {
        /* Appelle la routine SPEAK avec l'index pointé par RTEXT(I) */
        speak(rtext[i]);
    }
}

/*
 * MSPEAK(N) : Va chercher le message d'index N dans le tableau RTEXT,
 * puis appelle SPEAK pour l'afficher au joueur.
 */
void mspeak(int n) {
    if (rtext[n] != 0) {
        speak(rtext[n]);
    }
}
/*
 * SPEAK(N) : Affiche le message stocké dans le tableau LINES à partir de l'index N.
 * Le message s'arrête quand on rencontre une valeur négative (marqueur de fin).
 */

bool start(int dummy) {
    // Dans le portage moderne, on autorise le jeu par défaut.
    // L'original vérifiait WKDAY/WKEND par rapport à l'heure système.
    
    // Si SETUP est à 0, c'est que l'initialisation n'est pas faite
    if (setup == 0) return false;

    // Logique simplifiée pour un portage moderne :
    // On pourrait vérifier ici si on est en "Prime Time" (heures de bureau)
    // mais la plupart des versions PC retournent simplement 'true'.
    
    return true; 
}
/* * Simulation de la fonction RAN du FORTRAN IV.
 * En FORTRAN, RAN(1) initialisait souvent la graine ou retournait 
 * un nombre flottant entre 0 et 1. 
 * Ici, on l'utilise pour initialiser le générateur.
 */
int ran(int seed) {
    // Si tu veux que le jeu soit identique à chaque lancement (pour le debug)
    srand((unsigned int)seed); 
    return 0; 
}
void motd(bool alter) {
    // Le tableau MSG est statique pour conserver le message entre les appels
    static int msg[100];
    static bool initialised = false;

    // Initialisation au premier appel (100*-1)
    if (!initialised) {
        for (int i = 0; i < 100; i++) msg[i] = -1;
        initialised = true;
    }

    if (alter) goto L50;

    // --- Affichage du message ---
    int k = 0; // Index 0 en C pour l'index 1 en FORTRAN
L10:
    if (msg[k] < 0) return;
    
    // On affiche les segments de texte. Le format 14A5 
    // affiche 14 mots de 5 caractères.
    for (int i = k + 1; i < msg[k] - 1; i++) {
        // Fonction pour imprimer le texte packé (à implémenter selon votre stockage)
        print_packed_a5(msg[i]); 
    }
    printf("\n");

    k = msg[k]; // Saut vers la ligne suivante du message
    goto L10;

    // --- Saisie d'un nouveau message (Mode Wizard) ---
L50:
    int m = 0;
    mspeak(23); // "Please type the new message..."
    
L55:
    // Ici, on lirait l'entrée utilisateur. 
    // Le FORTRAN lit 15 mots (14 de texte + 1 de contrôle K).
    char buffer[80];
    if (fgets(buffer, 80, stdin) == NULL) goto L90;

    // (Logique de hachage et de stockage des caractères dans msg[m+1]...[m+14])
    // Si l'utilisateur tape juste 'Entrée' (K == ' '), on termine.
    if (buffer[0] == '\n' || buffer[0] == '\0') goto L60;

    // Si l'entrée est invalide, on affiche l'erreur 24
    // mspeak(24); goto L55;

L60:
    // On cherche la fin de la ligne (trim right)
    int last_k = m;
    for (int i = 1; i <= 14; i++) {
        int idx = m + 15 - i;
        if (msg[idx] != ' ') { 
            last_k = idx;
            goto L65;
        }
    }
    goto L90;

L65:
    msg[m] = last_k + 1; // Pointeur vers la ligne suivante
    m = last_k + 1;
    if (m + 14 < 100) goto L55;
    mspeak(25); // "Message too long!"

L90:
    msg[m] = -1; // Fin du message
}

/*
 * YES(S1, S2, S3) : Pose une question au joueur.
 * S1 : Index du message de la question (RTEXT).
 * S2 : Index du message si la réponse est "OUI".
 * S3 : Index du message si la réponse est "NON".
 * Retourne true pour "OUI", false pour "NON".
 */
bool yes(int s1, int s2, int s3) {
    char ans[80];

    if (s1 != 0) mspeak(s1); // Pose la question
    
    while (true) {
        printf("> ");
        if (fgets(ans, 80, stdin) == NULL) return false;

        // On convertit la réponse en minuscules pour simplifier
        char c = tolower((unsigned char)ans[0]);

        if (c == 'y' || c == 'o') { // 'y'es ou 'o'ui
            if (s2 != 0) mspeak(s2);
            return true;
        } else if (c == 'n') {
            if (s3 != 0) mspeak(s3);
            return false;
        }
        
        printf("Please answer Yes or No.\n");
    }
}

void carry(int object, int where) {
	int temp;
    /* --- Gestion de l'inventaire du joueur --- */
    if (object <= 100) {
        if (place[object] == -1) return; // Déjà porté, rien à faire
        place[object] = -1;             // -1 signifie "porté par le joueur"
        holdng++;                       // Incrémente le poids porté
    }

    /* --- Chirurgie de la liste chaînée ATLOC/LINK --- */
    
    // Cas 1 : L'objet est en tête de liste dans la pièce
    if (atloc[where] == object) {
        atloc[where] = link[object];
        return;
    }

    // Cas 2 : L'objet est plus loin dans la liste
    // On doit parcourir la liste pour trouver l'objet précédent (TEMP)
    temp = atloc[where];
    while (temp != 0) {
        if (link[temp] == object) {
            /* On a trouvé l'objet précédent ! 
               On fait "sauter" le lien par-dessus l'objet actuel. */
            link[temp] = link[object];
            return;
        }
        temp = link[temp];
    }
}



void move(int object, int where) {
    int from;

    /* --- Identification de l'origine ---
       Dans Adventure, les objets fixes (ID > 100) sont gérés 
       via le tableau FIXED (leur position est souvent immuable). */
    if (object > 100) {
        from = fixed[object - 100];
    } else {
        from = place[object];
    }

    /* --- Phase de retrait (CARRY) ---
       Si l'objet est déjà quelque part (entre le lieu 1 et 300), 
       on l'enlève de ce lieu. La fonction carry() se charge 
       de recoudre la liste chaînée ATLOC/LINK. */
    if (from > 0 && from <= 300) {
        carry(object, from);
    }

    /* --- Phase de placement (DROP) ---
       On dépose l'objet à sa nouvelle destination. */
    drop(object, where);
}

/**
 * PUT est identique à MOVE, sauf qu'elle retourne une valeur utilisée 
 * pour configurer les valeurs de PROP négatives pour les objets du dépôt.
 */
int put(int object, int where, int pval) {
    /* IMPLICIT INTEGER(A-Z) implique que tous les paramètres sont des entiers */

    /* On déplace physiquement l'objet vers le lieu spécifié */
    move(object, where);

    /* En Fortran : PUT = (-1) - PVAL. 
       Cela génère les valeurs -1, -2, etc., utilisées pour 
       supprimer les descriptions automatiques dans le Repository. */
    return (-1) - pval;
}

void dstroy(int object) {
    /* PERMANENTLY ELIMINATE "OBJECT" BY MOVING TO A NON-EXISTENT LOCATION. */

    /* On utilise la routine move pour placer l'objet au lieu 0. */
    /* Cela gère automatiquement le retrait des listes chaînées (atloc/link). */
    move(object, 0);
}

void juggle(int object) {
    /* JUGGLE AN OBJECT BY PICKING IT UP AND PUTTING IT DOWN AGAIN, THE PURPOSE
       BEING TO GET THE OBJECT TO THE FRONT OF THE CHAIN OF THINGS AT ITS LOC. */

    /* On récupère la position actuelle (lieu) et l'état fixe de l'objet */
    int i = place[object];
    int j = fixed[object];

    /* En appelant move vers le même lieu, l'objet est réinséré en tête de liste */
    move(object, i);

    /* On fait de même pour la partie "fixe" de l'objet (si applicable, 
       souvent utilisé pour les objets occupant deux lieux) */
    move(object + 100, j);
}

void getin(char *wd1, int *wd1x, char *wd2, int *wd2x) {
    char buffer[100];
    char s1[20], s2[20], s3[20];
    bool valid = false;

    // Initialisation par sécurité
    wd1[0] = '\0';
    wd2[0] = '\0';
    *wd1x = 0;
    *wd2x = 0;

    while (!valid) {
        printf("> ");
        if (fgets(buffer, sizeof(buffer), stdin) == NULL) {
            printf("\n[End of session]\n");
            exit(0);
        }

        // --- NETTOYAGE DU TAMPON (Fix pour le problème scanf) ---
        // Si le premier caractère est un saut de ligne, c'est un reste de scanf.
        // On l'ignore et on recommence la boucle.
        if (buffer[0] == '\n' && strlen(buffer) == 1) {
            continue; 
        }

        // Nettoyer le '\n' à la fin du buffer lu
        buffer[strcspn(buffer, "\n")] = 0;

        // On tente d'extraire jusqu'à 3 mots pour détecter les phrases trop longues
        s1[0] = s2[0] = s3[0] = '\0';
        int count = sscanf(buffer, "%19s %19s %19s", s1, s2, s3);

        if (count <= 0) {
            // Ligne vide (espaces uniquement), on redemande
            continue;
        }

        if (count > 2) {
            printf("\nPlease stick to 1- and 2-word commands.\n\n");
            continue;
        }

        // --- TRAITEMENT DES MOTS ---
        
        // Conversion en majuscules (obligatoire pour VOCAB)
        for (int i = 0; s1[i]; i++) s1[i] = toupper((unsigned char)s1[i]);
        for (int i = 0; s2[i]; i++) s2[i] = toupper((unsigned char)s2[i]);

        // Copie vers les variables de sortie
        strcpy(wd1, s1);
        strcpy(wd2, s2);

        // --- RECHERCHE VOCABULAIRE ---
        // wd1x et wd2x reçoivent l'ID numérique du mot
        *wd1x = vocab(wd1, -1);
        
        if (s2[0] != '\0') {
            *wd2x = vocab(wd2, -1);
        } else {
            *wd2x = 0; // Pas de deuxième mot
        }

        valid = true;
    }
}
/**
 * YESX - Gère les questions Oui/Non.
 * x : ID du message de la question.
 * y : ID du message si la réponse est "Oui".
 * z : ID du message si la réponse est "Non".
 * spk : Pointeur vers la fonction d'affichage (mspeak ou rspeak).
 */
bool yesx(int x, int y, int z, void (*spk)(int)) {
    char reply[20], junk_wd2[20];
    int junk_val1, junk_val2;

    while (true) {
        /* Affiche la question (si elle existe) */
        if (x != 0) spk(x);

        /* On utilise notre parser pour lire la réponse */
        getin(reply, &junk_val1, junk_wd2, &junk_val2);

        /* Vérification des variantes de "Oui" */
        if (strcmp(reply, "YES") == 0 || strcmp(reply, "Y") == 0) {
            if (y != 0) spk(y);
            return true;
        }

        /* Vérification des variantes de "Non" */
        if (strcmp(reply, "NO") == 0 || strcmp(reply, "N") == 0) {
            if (z != 0) spk(z);
            return false;
        }

        /* Si le joueur tape n'importe quoi d'autre */
        printf("\nPlease answer Yes or No.\n");
    }
}

bool yesm(int x, int y, int z) {
    return yesx(x, y, z, mspeak);
}

void datime(int *d, int *t) {
    time_t now;
    struct tm *lt;
    
    time(&now);
    lt = localtime(&now);

    // T : Minutes passées minuit
    *t = (lt->tm_hour * 60) + lt->tm_min;

    // D : Jours depuis le 01-JAN-1977
    // tm_year est le nombre d'années depuis 1900.
    // Pour 1977, tm_year vaut 77.
    int current_year = lt->tm_year + 1900;
    int days = 0;

    // 1. Calcul des jours pour les années pleines entre 1977 et aujourd'hui
    for (int y = 1977; y < current_year; y++) {
        days += 365;
        // Règle des années bissextiles
        if ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0)) {
            days++;
        }
    }

    // 2. Ajout des jours de l'année en cours (tm_yday va de 0 à 365)
    days += lt->tm_yday;

    *d = days;
}

bool wizard(int dummy) {
    int val[6]; // On utilise 1-5 pour correspondre au Fortran
    int d, t, x, y, z;
    char word[20], wd2[20];
    char magic_word[20];
    int wd1x, wd2x;

    /* Le jeu demande : "Êtes-vous un Wizard ?" */
    if (!yesm(16, 0, 7)) return false;

    /* Première étape : Le mot magique global (défini dans MAINT) */
    mspeak(17); // "Prouvez-le. Quel est le mot magique ?"
    getin(word, &wd1x, wd2, &wd2x);
    
    if (strcmp(word, magic_word) != 0) goto L99;

    /* Deuxième étape : Défi Aléatoire (Challenge-Response) */
    datime(&d, &t);
    t = t * 2 + 1;
    
    char challenge[6] = "@@@@@"; // Template de 5 caractères
    
    for (y = 1; y <= 5; y++) {
        x = 79 + (d % 5);
        d = d / 5;
        for (z = 1; z <= x; z++) {
            t = (t * 1027) % 1048576; // Générateur congruentiel linéaire
        }
        val[y] = (t * 26) / 1048576 + 1;
        challenge[y-1] = (char)(val[y] + 64); // Conversion en lettre A-Z
    }

    if (yesm(18, 0, 0)) goto L99; // "Voulez-vous que je génère le défi ?"

    printf("\n %s\n", challenge);
    
    /* Lecture de la réponse du joueur */
    getin(word, &wd1x, wd2, &wd2x);
    
    /* Calcul de la réponse attendue basée sur l'heure et le secret MAGNM */
    datime(&d, &t);
    t = (t / 60) * 40 + (t / 10) * 10;
    d = magnm; // Le nombre magique secret configuré par le Wizard
    
    char response[6] = "";
    for (y = 1; y <= 5; y++) {
        z = (y % 5) + 1;
        /* La formule mathématique secrète du Wizard */
        x = ((abs(val[y] - val[z]) * (d % 10) + (t % 10)) % 26) + 1;
        t = t / 10;
        d = d / 10;
        response[y-1] = (char)(x + 64);
    }

    /* Comparaison de la réponse tapée avec la réponse calculée */
    if (strcmp(word, response) != 0) goto L99;

    /* Succès ! */
    mspeak(19); // "Par George, vous êtes vraiment un Wizard !"
    return true;

L99:
    /* Échec : L'imposteur est démasqué */
    mspeak(20); // "Aha ! Un imposteur !"
    return false;
}

/**
 * HOURSX - Affiche les plages d'ouverture pour un bitmap donné.
 * h    : Le bitmap de 24 bits (1 = fermé, 0 = ouvert)
 * day1 : Première partie du nom du jour (ex: "MON -")
 * day2 : Seconde partie du nom du jour (ex: " FRI:")
 */
void hoursx(int h, const char *day1, const char *day2) {
    bool first = true;
    int from = -1;

    /* Cas particulier : Le bitmap est à 0 (aucun bit de fermeture) */
    if (h == 0) {
        printf("          %s%s  OPEN ALL DAY\n", day1, day2);
        return;
    }

    /* Boucle principale de balayage des 24 heures */
    while (from < 23) {
        from++;
        
        /* On cherche le début d'une plage d'ouverture (bit à 0)
           On décale 1 de 'from' positions vers la gauche */
        if ((h & (1 << from)) != 0) {
            // Si le bit est à 1, la grotte est fermée à cette heure-là.
            continue; 
        }

        /* Si on arrive ici, l'heure 'from' est ouverte. 
           On cherche maintenant jusqu'à quand (TILL) */
        int till = from;
        while (till < 24) {
            till++;
            // On s'arrête si on trouve un bit à 1 (fermeture) ou si on atteint 24h
            if (till == 24 || (h & (1 << till)) != 0) {
                break;
            }
        }

        /* Affichage de la plage trouvée */
        if (first) {
            // Première plage : on affiche le nom du jour
            printf("          %s%s%4d:00 TO%3d:00\n", day1, day2, from, till);
        } else {
            // Plages suivantes : on indente pour aligner sous la première
            printf("                    %4d:00 TO%3d:00\n", from, till);
        }

        first = false;
        from = till; // On reprend la recherche après cette plage
    }

    /* Si on a parcouru les 24h et que 'first' est toujours vrai, 
       c'est que tous les bits étaient à 1. */
    if (first) {
        printf("          %s%s  CLOSED ALL DAY\n", day1, day2);
    }
}
/* Note : On suppose que hname est déjà un char[21] dans votre structure globale */

void hours() {
    printf("\n");

    /* Affichage des horaires via la routine auxiliaire HOURSX */
    // Le Fortran passait des chaînes de 5 caractères packées (Hollerith). 
    // En C, on passe simplement des pointeurs de chaînes.
    hoursx(wkday, "MON -", " FRI:");
    hoursx(wkend, "SAT -", " SUN:");
    hoursx(holid, "HOLID", "AYS: ");

    int d, t;
    datime(&d, &t);

    /* Vérification de la validité de la période de vacances */
    if (hend < d || hend < hbegin) {
        return;
    }

    /* Sommes-nous actuellement en vacances ? */
    if (hbegin <= d) {
        // En Fortran 4A5 = 20 caractères. %s en C fait l'affaire.
        printf("\nTODAY IS A HOLIDAY, NAMELY %s\n", hname);
        return;
    }

    /* Sinon, calcul du temps restant avant les prochaines vacances */
    int diff = hbegin - d;
    const char *day_label = (diff == 1) ? "DAY, " : "DAYS,";

    printf("\nTHE NEXT HOLIDAY WILL BE IN %3d %s NAMELY %s\n", diff, day_label, hname);
}

/**
 * NEWHRX - Saisie interactive des plages de fermeture.
 * day1, day2 : Les chaînes identifiant le type de jour (ex: "WEEKD", "AYS:")
 * Retourne un entier (bitmap) où 1 = fermé.
 */
int newhrx(const char *day1, const char *day2) {
    int bitmap = 0;
    float from_val, till_val;

    printf(" PRIME TIME ON %s%s\n", day1, day2);

    while (true) {
        printf(" FROM:");
        // Format G en Fortran : accepte du texte vide ou numérique.
        // En C, on vérifie si scanf réussit à lire un nombre.
        if (scanf("%f", &from_val) != 1) {
            // Si l'utilisateur tape "Entrée" ou du texte non-numérique, on termine.
            while (getchar() != '\n'); // Vide le buffer
            break;
        }

        int from = (int)from_val;
        if (from < 0 || from >= 24) break;

        printf(" TILL:");
        if (scanf("%f", &till_val) != 1) {
            while (getchar() != '\n');
            break;
        }

        int till = (int)till_val;
        // Le Fortran fait TILL = TILL - 1 car la fermeture est inclusive 
        // de l'heure de début jusqu'au début de l'heure de fin.
        till--;

        if (till < from || till >= 24) break;

        /* On remplit le bitmap entre FROM et TILL */
        for (int i = from; i <= till; i++) {
            bitmap |= (1 << i);
        }
        
        // On recommence pour ajouter une autre plage (ex: 9-12 puis 14-17)
    }

    return bitmap;
}

void newhrs() {
    /* Message 21 : "Enter new prime time hours (closed time)..." */
    mspeak(21);

    /* On met à jour les trois bitmaps via NEWHRX */
    // Note : On passe les chaînes de caractères au lieu des constantes Hollerith
    wkday = newhrx("WEEKD", "AYS:");
    wkend = newhrx("WEEKE", "NDS:");
    holid = newhrx("HOLID", "AYS:");

    /* Message 22 : "New hours are now in effect:" */
    mspeak(22);

    /* Affiche le nouveau planning pour vérification */
    hours();
}
void maint() {
    float x_float;
    char x_str[20], y_str[20];
    int x_int, y_int;
    int d, t;
    

    /* Vérifie si l'utilisateur a les droits de "Wizard" */
    if (!wizard(0)) return;

    bool bkllin = false;

    /* Modification des heures d'accès au jeu */
    if (yesm(10, 0, 0)) hours();
    if (yesm(11, 0, 0)) newhrs();

    /* Gestion des jours fériés ou périodes spéciales */
    if (yesm(26, 0, 0)) {
        mspeak(27); // "Date de début ?"
        scanf("%f", &hbegin);
        
        mspeak(28); // "Durée ?"
        scanf("%f", &hend);
        
        datime(&d, &t); // On récupère la date système
        hbegin += d;
        hend = hbegin + hend - 1;
        
        mspeak(29); // "Nom de l'événement ?"
        scanf("%s", hname); // En C, on utilise un tableau char
    }

    /* Durée d'une "partie courte" (Demo mode) */
    printf("LENGTH OF SHORT GAME (NULL TO LEAVE AT %d): ", short_game);
    // Simule l'entrée 'G' du Fortran (numérique ou vide)
    if (scanf("%f", &x_float) == 1 && x_float > 0) {
        short_game = (int)x_float;
    }

    /* Changement du mot magique pour invoquer le mode maintenance */
    mspeak(12); // "Quel sera le nouveau mot magique ?"
    getin(x_str, &x_int, y_str, &y_int);
    if (x_str[0] != '\0' && x_str[0] != ' ') {
        strcpy(magic_word, x_str);
    }

    /* Seuil numérique associé à la magie */
    mspeak(13);
    if (scanf("%f", &x_float) == 1 && x_float > 0) {
        magnm = (int)x_float;
    }

    /* Latence pour le redémarrage (protection anti-spam) */
    printf("LATENCY FOR RESTART (NULL TO LEAVE AT %d): ", latncy);
    if (scanf("%f", &x_float) == 1 && x_float > 0) {
        if (x_float < 45) mspeak(30); // Message de prévention si trop court
        latncy = (x_float > 45) ? (int)x_float : 45;
    }

    /* Message du jour (MOTD) */
    if (yesm(14, 0, 0)) motd(true);

    /* --- Finalisation des tweaks --- */
    saved = 0;   // Force le système à considérer que rien n'est encore sauvegardé
    setup = 2;   // Flag indiquant que le jeu a été modifié manuellement
    abb[1] = 0;  // Réinitialise la description du premier lieu (la Cabane)
    
    mspeak(15);  // "Maintenance terminée."
    bkllin = true;
    
    ciao();      // Quitte le jeu pour valider les changements
}

int main(void) {
    // 1. VARIABLES MNÉMONIQUES (Initialisées sans "int" car déjà globales)
   /* int keys=0, grate=0, cage=0, rod=0, rod2=0, steps=0, bird=0, door=0, pillow=0, snake=0, fissur=0;
    int tablet=0, clam=0, oyster=0, magzin=0, dwarf=0, knife=0, food=0;
    int plant=0, plant2=0, axe=0, mirror=0, dragon=0, chasm=0, troll=0, troll2=0, bear=0, messag=0, vend=0, batter=0;
    int nugget=0, coins=0, chest=0, eggs=0, tridnt=0, vase=0, emrald=0, pyram=0, pearl=0, rug=0, chain=0, spices=0;
    int back=0, look=0, cave=0, null=0, entrnc=0, dprssn=0, say=0, lock=0, throw=0, find=0, invent=0;
    */
	loc=0;

    // 2. VARIABLES DE LOGIQUE (Initialisées avec les valeurs par défaut du Fortran)
    int clock1 = 30, clock2 = 50, limit = 330;
    int tally = 0, tally2 = 0, turns = 0, foobar = 0, dflag = 0;
    int dkill = 0, numdie = 0, maxdie = 0, dtotal = 0, attack = 0, stick = 0;
    int detail = 0, abbnum = 5, spk = 0, knfloc = 0, iwest = 0, bonus = 0;
    int oldlc2 = 0, daltlc = 18, chloc = 114, chloc2 = 140;
    int maxtrs = 79, hntmax = 0, obj = 0, verb = 0, hint = 0;
    
    // 3. VARIABLES TECHNIQUES
    int xxd, xxt, yyd, yyt, last_link_ptr = 0, newloc = 0, kk = 0, i=0, j=0, k=0;;
    int sect, oldloc = -1, tabndx = 1; // Start tabndx at 1, as Fortran arrays were 1-indexed

    printf(" INITIALISING...\n");

    // Initialisation des tableaux
    for (int i = 0; i <= 300; i++) {
        if (i < 151) { ltext[i] = stext[i] = key[i] = cond[i] = 0; }
        if (i < 101) { ptext[i] = place[i] = fixed[i] = prop[i] = plac[i] = fixd[i] = 0; }
        if (i < 206) { rtext[i] = 0; }
        if (i < 36)  { mtext[i] = 0; }
    }

L1001:    	
    FILE *unit1 = fopen("adven.txt", "r");
    if (!unit1) {
    	perror("Erreur ouverture adven.txt");
    	exit(EXIT_FAILURE);
	}
    if (unit1 == NULL) { printf("Erreur : adven.txt introuvable.\n"); return 1; }

    int linuse = 1; int trvs = 1; int clsses = 1;

L1002:
    // Lecture propre du numéro de section (saute tout ce qui n'est pas un chiffre)
    char temp_sect[10];
    if (fscanf(unit1, "%9s", temp_sect) != 1) { fclose(unit1); goto L1100; }
    if (strcmp(temp_sect, "-1") == 0) goto L1002; 
    sect = atoi(temp_sect);
    if (sect == 0 && temp_sect[0] != '0') goto L1002; // Si c'est du texte, on passe au suivant

    oldloc = -1; last_link_ptr = 0;
    switch (sect) {
        case 1: case 2: case 5: case 6: case 10: case 12: 
            while (fscanf(unit1, "%d", &loc) == 1 && loc != -1) {
                // Vider les espaces restants sur la ligne
                int dump_c; do { dump_c = fgetc(unit1); } while (dump_c == ' ' || dump_c == '\t');
                if (dump_c != '\n' && dump_c != EOF) ungetc(dump_c, unit1);

                char lineBuf[256];
                if (fgets(lineBuf, sizeof(lineBuf), unit1) == NULL) break;
                size_t len = strlen(lineBuf);
                while(len > 0 && isspace(lineBuf[len-1])) lineBuf[--len] = '\0';
                
                char padded[76]; memset(padded, ' ', 75); padded[75] = '\0';
                memcpy(padded, lineBuf, (len > 70) ? 70 : len);

                for (int j = 1; j <= 15; j++) {
                    uint64_t v = 0;
                    for (int n = 0; n < 5; n++) v = (v << 8) | (unsigned char)padded[(j-1)*5+n];
                    lines[linuse + j] = v;
                }
                kk = linuse + 14;
                while(kk > linuse && (lines[kk] == 0x2020202020ULL || lines[kk] == 0)) kk--;
                lines[linuse] = kk;

                if (loc == oldloc && last_link_ptr > 0) lines[last_link_ptr] = linuse;
                else {
                    if (sect == 1) ltext[loc] = linuse;
                    else if (sect == 2) stext[loc] = linuse;
                    else if (sect == 5) ptext[loc] = linuse;
                    else if (sect == 6) rtext[loc] = linuse;
                    else if (sect == 10) { ctext[clsses] = linuse; cval[clsses] = loc; clsses++; }
                    else if (sect == 12) mtext[loc] = linuse;
                }
                last_link_ptr = kk + 1; lines[last_link_ptr] = -1;
                oldloc = loc; linuse = kk + 2;
            }
            goto L1002;

        case 3: // Section Voyage
            {
                char line[512];
                // On utilise fgets pour lire la ligne entière
                while (fgets(line, sizeof(line), unit1)) {
                    int loc_id, dest, v;
                    char *ptr = line;
                    int offset;

                    // On cherche le premier nombre (le lieu d'origine)
                    if (sscanf(ptr, "%d%n", &loc_id, &offset) != 1) continue;
                    if (loc_id == -1) break; // Fin de section
                    ptr += offset;

                    // On cherche le deuxième nombre (la destination)
                    if (sscanf(ptr, "%d%n", &dest, &offset) != 1) continue;
                    ptr += offset;

                    // On enregistre l'index de départ pour ce lieu dans le tableau 'key'
                    if (key[loc_id] == 0) key[loc_id] = trvs;
                    else travel[trvs - 1] = abs(travel[trvs - 1]);

                    // On lit tous les verbes de mouvement sur la même ligne
                    while (sscanf(ptr, "%d%n", &v, &offset) == 1) {
                        if (v == 0) break; // Convention de fin de ligne (si présente)
                        if (trvs < TRV_SIZE) {
                            travel[trvs++] = (dest * 1000) + v;
                        }
                        ptr += offset;
                    }
                    // Signe négatif pour marquer la fin de la liste pour ce lieu
                    if (trvs > 1) travel[trvs - 1] = -travel[trvs - 1];
                }
            }
            goto L1002;

        case 4: // Vocabulaire (remplit le dictionnaire)
            {
                char line[512];
                while (fgets(line, sizeof(line), unit1)) {
                    int val;
                    if (sscanf(line, "%d", &val) != 1) continue;
                    if (val == -1) break;

                    tabsiz++;
                    ktab[tabsiz] = val;
                    
                    // On se positionne après le nombre pour lire le mot
                    char *p = line;
                    while(isspace(*p)) p++; // skip spaces before number
                    while(isdigit(*p) || *p == '-') p++; // skip number
                    
                    // On utilise une version robuste pour charger le mot de 5 lettres
                    uint64_t packed = 0;
                    char word[6] = "     ";
                    int count = 0;
                    while(isspace(*p)) p++; // skip spaces before word
                    while(*p && !isspace(*p) && count < 5) {
                        word[count++] = toupper((unsigned char)*p++);
                    }
                    
                    for (int n = 0; n < 5; n++) {
                        packed = (packed << 8) | (unsigned char)word[n];
                    }
                    atab[tabsiz] = packed; // Store raw, or be consistent with vocab()
                }
            }
            goto L1002;

        case 7: // Objets (Lieu initial et état fixe)
            {
                char line[256];
                // On utilise fgets pour consommer la ligne entière
                while (fgets(line, sizeof(line), unit1)) {
                    int n = sscanf(line, "%d %d %d", &i, &j, &k);
                    if (n < 1) continue;
                    if (i == -1) break; // Fin de section
                    place[i] = plac[i] = j;
                    fixed[i] = fixd[i] = (n == 3) ? k : 0;
                }
            }
            goto L1002;

        case 8: // Verbes (Messages d'action)
            {
                char line[256];
                while (fgets(line, sizeof(line), unit1)) {
                    if (sscanf(line, "%d %d", &i, &j) == 2) {
                        actspk[i] = j;
                    } else if (line[0] == '-' && line[1] == '1') {
                        break; // Fin de section
                    }
                }
            }
            goto L1002;

        case 9: // Conditions - Flags (Lumière, Liquides, etc.)
            {
                char line[1024];
                while (fgets(line, sizeof(line), unit1)) {
                    int bit, val, offset;
                    char *ptr = line;
                    if (sscanf(ptr, "%d%n", &bit, &offset) != 1) continue;
                    if (bit == -1) break;
                    ptr += offset;
                    // On lit tous les numéros de lieux sur la même ligne
                    while (sscanf(ptr, "%d%n", &val, &offset) == 1) {
                        if (val > 0 && val <= 300) {
                            cond[val] |= (1 << bit);
                        }
                        ptr += offset;
                    }
                }
            }
            goto L1002;
        case 11: // Hints
            while (fscanf(unit1, "%d", &k) == 1 && k != -1) {
                for (int n = 0; n < 4; n++) fscanf(unit1, "%d", &hints[k][n]);
                if (k > hntmax) hntmax = k;
            }
            goto L1002;
            
        default: goto L1100;
    }
L1100:
    // --- ICI ON ASSIGNE AUX VARIABLES GLOBALES (Pas de "int") ---
    // (Note : ces variables doivent être déclarées au début de main sans "int")
    gameObjet.keys   = vocab("KEYS", 1);    gameObjet.lamp   = vocab("LAMP", 1);
    gameObjet.grate  = vocab("GRATE", 1);   gameObjet.cage   = vocab("CAGE", 1);
    gameObjet.rod    = vocab("ROD", 1);     gameObjet.rod2   = gameObjet.rod + 1;
    gameObjet.steps  = vocab("STEPS", 1);   gameObjet.bird   = vocab("BIRD", 1);
    gameObjet.door   = vocab("DOOR", 1);    gameObjet.pillow = vocab("PILLO", 1);
    gameObjet.snake  = vocab("SNAKE", 1);   gameObjet.fissur = vocab("FISSU", 1);
    gameObjet.tablet = vocab("TABLE", 1);   gameObjet.clam   = vocab("CLAM", 1);
    gameObjet.oyster = vocab("OYSTE", 1);   gameObjet.magzin = vocab("MAGAZ", 1);
    gameObjet.dwarf  = vocab("DWARF", 1);   gameObjet.knife  = vocab("KNIFE", 1);
    gameObjet.food   = vocab("FOOD", 1);    gameObjet.bottle = vocab("BOTTL", 1);
    gameObjet.water  = vocab("WATER", 1);   gameObjet.oil    = vocab("OIL", 1);
    gameObjet.plant  = vocab("PLANT", 1);   gameObjet.plant2 = gameObjet.plant + 1;
    gameObjet.axe    = vocab("AXE", 1);     gameObjet.mirror = vocab("MIRRO", 1);
    gameObjet.dragon = vocab("DRAGO", 1);   gameObjet.chasm  = vocab("CHASM", 1);
    gameObjet.troll  = vocab("TROLL", 1);   gameObjet.troll2 = gameObjet.troll + 1;
    gameObjet.bear   = vocab("BEAR", 1);    gameObjet.messag = vocab("MESSA", 1);
    gameObjet.vend   = vocab("VENDI", 1);   gameObjet.batter = vocab("BATTE", 1);
    gameObjet.nugget = vocab("GOLD", 1);    gameObjet.coins  = vocab("COINS", 1);
    gameObjet.chest  = vocab("CHEST", 1);   gameObjet.eggs   = vocab("EGGS", 1);
    gameObjet.tridnt = vocab("TRIDE", 1);   gameObjet.vase   = vocab("VASE", 1);
    gameObjet.emrald = vocab("EMERA", 1);   gameObjet.pyram  = vocab("PYRAM", 1);
    gameObjet.pearl  = vocab("PEARL", 1);   gameObjet.rug    = vocab("RUG", 1);
    gameObjet.chain  = vocab("CHAIN", 1);   gameObjet.spices = vocab("SPICE", 1);
    gameObjet.back   = vocab("BACK", 0);    gameObjet.look   = vocab("LOOK", 0);
    gameObjet.cave   = vocab("CAVE", 0);    gameObjet.null   = vocab("NULL", 0);
    gameObjet.entrnc = vocab("ENTRA", 0);   gameObjet.dprssn = vocab("DEPRE", 0);
    gameObjet.say    = vocab("SAY", 2);     gameObjet.lock   = vocab("LOCK", 2);
    gameObjet.throw  = vocab("THROW", 2);   gameObjet.find   = vocab("FIND", 2);
    gameObjet.invent = vocab("INVEN", 2);
    

    // Initialisation du reste...
    // (Garder tes boucles L1101, L1102, L1200, L1300 telles quelles)

    // --- CALCUL DES VRAIES STATISTIQUES ---
    int count_loc = 0; for (int k=1; k<=150; k++) if (ltext[k]!=0) count_loc++;
    int count_obj = 0; for (int k=1; k<=100; k++) if (ptext[k]!=0) count_obj++;
    int count_rtext = 0; for (int k=1; k<=205; k++) if (rtext[k]!=0) count_rtext++;

L1991:
    printf("\n TABLE SPACE USED:\n");
    printf(" %6d OF %6d WORDS OF MESSAGES\n", linuse, linsiz);
    printf(" %6d OF %6d TRAVEL OPTIONS\n", trvs - 1, trvsiz);
    printf(" %6d OF %6d VOCABULARY WORDS\n", tabsiz, tabsiz_limit);
    printf(" %6d OF %6d LOCATIONS\n", count_loc, locsiz);
    printf(" %6d OF %6d OBJECTS\n", count_obj, 100);
    printf(" %6d OF %6d RTEXT MESSAGES\n", count_rtext, rtxsiz);

	
	// On initialise les listes chaînées atloc/link en "déposant" 
    // chaque objet à son emplacement chargé depuis le fichier.
	for (int i = 1; i <= 100; i++) {
        if (place[i] != 0) {
            int initial_loc = place[i];
            place[i] = 0; // On remet à 0 car drop() va l'incrémenter/gérer
            drop(i, initial_loc);
        }
    }

    poof();
    printf("INIT DONE. PRESS ENTER TO START.\n");
    getchar();

L1:
    	// START(0) détermine si on est en mode démo ou normal
    	demo = start(0);
	
    	// MOTD affiche le "Message Of The Day" (les news du serveur)
    	motd(false);
	
    	// Initialisation du générateur de nombres aléatoires
    	i = ran(1);
	
    	/* Demande au joueur s'il veut les instructions (Message RTEXT 65).
       	HINTED(3) stocke cette préférence (True si le joueur connaît déjà le jeu). */
    	hinted[3] = yes(65, 1, 0);
	
    	newloc = 1;  // Prochaine destination : l'entrée
    	loc = 1;     // Position actuelle : l'entrée
    	setup = 3;   // État 3 : Le jeu est officiellement en cours

    	/* Gestion de la batterie de la lampe :
       	Si le joueur demande les instructions (débutant), on lui donne 1000 tours.
       	Sinon (expert), il n'a que 330 tours de lumière. */
    	limit = 330;
    	if (hinted[3]) {
        	limit = 1000;
    	}
L2:
    	/* --- Gestion de la fermeture de la grotte ---
       	Si la grotte ferme (CLOSNG est vrai), on interdit de sortir 
       	vers les lieux extérieurs (NEWLOC < 9) sauf exception. */
    	if (newloc >= 9 || newloc == 0 || !closng) {
        	goto L71; // Tout va bien, on continue vers l'affichage
    	}
	
    	/* Si on arrive ici, c'est que le joueur tente de sortir 
       	alors que la grille est fermée ou en train de fermer. */
    	mspeak(130);    // Message 130 : "The cave is closing..."
    	newloc = loc;   // On force le joueur à rester là où il est
	
    	/* Déclenchement de la panique */
    	if (!panic) {
        	clock2 = 15; // Il ne reste plus que 15 tours avant la fin !
    	}
    	panic = true;

L71:
    	/* --- Les nains bloquent-ils le passage ? --- */
    	
    	/* On saute la vérification si :
       	1. Le joueur ne bouge pas (NEWLOC == LOC)
       	2. Le mouvement est forcé (FORCED)
       	3. Le lieu actuel interdit le séjour des nains (BITSET bit 3) */
    	if (newloc == loc || forced(loc) || bitset(loc, 3)) {
        	goto L74;
    	}
	
    	/* Boucle sur les 5 nains (le 6ème, le pirate, n'est pas concerné ici) */
    	for (i = 1; i <= 5; i++) {
        	/* Si l'ancienne position du nain (ODLOC) correspond à la destination 
           	du joueur ET que le nain a déjà vu le joueur... */
        	if (odloc[i] == newloc && dseen[i]) {
            	newloc = loc;   // Le joueur est repoussé !
            	mspeak(2);      // Message 2 : "A little dwarf with a big knife blocks your way."
            	goto L74;       // Inutile de vérifier les autres nains
        	}
    	}
	
L73:
    	// Fin de la boucle (CONTINUE en FORTRAN)
    	;
    	
	
L74:
    	/* Mise à jour officielle de la position du joueur */
    	loc = newloc;
    	
		// --- Logique de gestion des nains ---

    	/* On ignore les nains si :
       	1. Le joueur est "mort" (LOC == 0)
       	2. Le mouvement est forcé (FORCED)
       	3. On entre dans une zone interdite aux nains (BITSET bit 3, ex: après le Troll) */
    	if (loc == 0 || forced(loc) || bitset(newloc, 3)) {
        	goto L2000;
    	}
	
    	/* Si les nains sont déjà actifs (DFLAG > 0), on saute à la gestion du mouvement */
    	if (dflag != 0) {
        	goto L6000;
    	}
	
    	/* Activation initiale : les nains se réveillent quand on atteint le lieu 15 */
    	if (loc >= 15) {
        	dflag = 1;
    	}
    	goto L2000;
	
    	// --- Première rencontre avec les nains ---
L6000:
    	if (dflag != 1) {
        	goto L6010; // Gestion normale du mouvement (plus loin dans le code)
    	}
	
    	/* Il y a une petite chance (5%) que les nains apparaissent après le lieu 15 */
    	if (loc < 15 || pct(95)) {
        	goto L2000;
    	}
	
    	/* Début de l'attaque ! On passe à DFLAG = 2 */
    	dflag = 2;
	
    	/* Tirage au sort : on "tue" potentiellement 0, 1 ou 2 nains avant qu'ils n'arrivent
       	pour varier la difficulté de la partie. */
    	for (i = 0; i < 2; i++) {
        	j = 1 + (rand() % 5); // Sélection d'un nain aléatoire entre 1 et 5
        	if (pct(50) && saved == -1) {
            	dloc[j] = 0; // Le nain J est retiré du jeu
        	}
    	}
	
    	/* On vérifie si un nain survivant est pile sur le joueur. 
       	Si oui, on le déplace vers le lieu alternatif (DALTLC) pour éviter 
       	une collision immédiate injuste. */
    	for (i = 1; i <= 5; i++) {
        	if (dloc[i] == loc) {
            	dloc[i] = daltlc;
        	}
        	odloc[i] = dloc[i];
    	}
	
    	/* Déclenchement de l'événement visuel */
    	mspeak(3);          // Message 3 : "A little dwarf just walked around a corner..."
    	drop(gameObjet.axe, loc);     // Le nain lance une hache et la rate : la hache tombe au sol !
    	
    	goto L2000;

L6010:
    	dtotal  = 0;
    	attack = 0;
    	stick = 0;
	
    	for (i = 1; i <= 6; i++) {
        	if (dloc[i] == 0) goto L6030; // Ce nain est mort ou désactivé
	
        	int j = 0; // Index pour le tableau de mouvements possibles (TK)
        	int kk = key[dloc[i]];
        	if (kk == 0) goto L6016;
	
L6012:
        	// Calcul de la destination potentielle à partir du tableau TRAVEL
        	newloc = (abs(travel[kk]) / 1000) % 1000;
	
        	/* --- FILTRES DE MOUVEMENT DES NAINS ---
           	Un nain ne choisit PAS une direction si :
           	1. NEWLOC > 300 (Lieu spécial/inexistant)
           	2. NEWLOC < 15  (Interdit de remonter à la surface)
           	3. NEWLOC == ODLOC[i] (Évite de faire demi-tour)
           	4. Déjà dans la liste des choix (TK) ou trop de choix (J >= 20)
           	5. NEWLOC == DLOC[i] (Rester sur place)
           	6. FORCED(NEWLOC) (Ne tombe pas dans les pièges/puits)
           	7. C'est le Pirate (I=6) et le lieu est interdit (Bit 3)
           	8. La règle de mouvement est de type 100 (mouvement spécial)
        	*/
        	if (newloc > 300 || newloc < 15 || newloc == odloc[i] ||
            	(j > 0 && newloc == tk[j-1]) || j >= 19 ||
            	newloc == dloc[i] || forced(newloc) ||
            	(i == 6 && bitset(newloc, 3)) ||
            	(abs(travel[kk]) / 1000000) == 100) {
            	goto L6014;
        	}
	
        	tk[j] = newloc;
        	j++;

L6014:
        	kk++;
        	// Si la valeur est positive, il y a d'autres déplacements possibles pour ce lieu
        	if (travel[kk - 1] >= 0) goto L6012;

L6016:
        	/* Si aucun mouvement n'est possible, le nain retourne à sa position précédente.
           	Sinon, on choisit une direction au hasard parmi les J options. */
        	tk[j] = odloc[i]; 
        	if (j >= 1) {
            	j = rand() % j; // Sélection aléatoire
        	} else {
            	j = 0;
        	}

        	odloc[i] = dloc[i];
        	dloc[i] = tk[j];

        	/* --- GESTION DE LA VISIBILITÉ ---
           	Le nain voit le joueur s'il est déjà en mode "poursuite" (DSEEN) 
           	OU s'il arrive/part du lieu où se trouve le joueur. */
        	dseen[i] = (dseen[i] && loc >= 15) || (dloc[i] == loc || odloc[i] == loc);

        	if (!dseen[i]) goto L6030;

        	/* Si le nain a vu le joueur, il se téléporte sur sa case pour l'attaquer */
        	dloc[i] = loc;

        	if (i != 6) goto L6027; // Si ce n'est pas le pirate, on va vers l'attaque
        	
			/* --- Logique du Pirate --- */
		
    		/* Le pirate vous laisse tranquille si :
       		1. Vous êtes dans la pièce du coffre (CHLOC)
       		2. OU si le coffre a déjà été trouvé/ouvert (PROP(CHEST) >= 0) */
    		if (loc == chloc || prop[gameObjet.chest] >= 0) {
        		goto L6030;
    		}
		
    		int k = 0; // k devient 1 si un trésor est présent dans la pièce
		
    		/* On boucle sur tous les trésors (généralement de l'ID 50 à MAXTRS) */
    		for (int j = 50; j <= maxtrs; j++) {
        		/* Exception : Le pirate ne vole pas la Pyramide si vous êtes dans 
           		la Plover Room ou la Dark Room (ce serait trop facile de la perdre là). */
        		if (j == gameObjet.pyram && (loc == plac[gameObjet.pyram] || loc == plac[gameObjet.emrald])) {
            		continue; 
        		}
		
        		/* Si le joueur porte un trésor... */
        		if (toting(j)) goto L6022; // On saute vers le vol effectif
		
        		/* On vérifie si un trésor est posé ici (pour savoir si le pirate doit se montrer) */
        		if (here(j)) k = 1;
    		}
		
    		/* --- Événement : Découverte du message du pirate ---
       		Si tous les trésors sauf un (le coffre) ont été trouvés (TALLY == TALLY2 + 1),
       		que le joueur n'a pas encore vu le message de nargage,
       		et que la lampe est allumée... le pirate se montre ! */
    		if (tally == (tally2 + 1) && k == 0 && place[gameObjet.messag] == 0 &&
        		here(gameObjet.lamp) && prop[gameObjet.lamp] == 1) {
        		goto L6025;
    		}
		
    		/* Si le pirate a bougé (ODLOC != DLOC) et qu'il y a 20% de chance,
       		on affiche un message d'ambiance (bruit de pas, ombre...). */
    		if (odloc[6] != dloc[6] && pct(20)) {
        		mspeak(127); // Message 127 : "There are faint footsteps in the distance."
    		}
		
    		goto L6030;

L6022:
    		/* --- Le Pirate vous détrousse ! --- */
    		mspeak(128); // "Out from the shadows steals a skinny little with a huge knife..."
		
    		/* Si c'est la première fois qu'il nous vole, on place le coffre 
       		et le message de nargage dans son antre (le labyrinthe). */
    		if (place[gameObjet.messag] == 0) {
        		move(gameObjet.chest, chloc);
    		}
    		move(gameObjet.messag, chloc2);
		
    		/* Le pirate balaie tous les trésors (ID 50 à MAXTRS) */
    		for (int j = 50; j <= maxtrs; j++) {
        		// Toujours l'exception de la pyramide dans les pièces sombres
        		if (j == gameObjet.pyram && (loc == plac[gameObjet.pyram] || loc == plac[gameObjet.emrald])) {
            		continue;
        		}
		
        		/* S'il y a un trésor au sol (AT) et qu'il n'est pas fixe, 
           		le pirate le ramasse d'abord (CARRY) pour pouvoir le déplacer. */
        		if (at(j) && fixed[j] == 0) {
            		carry(j, loc);
        		}
		
        		/* Si le joueur porte le trésor (TOTING), le pirate le lui prend 
           		et l'envoie directement dans son antre (CHLOC). */
        		if (toting(j)) {
            		drop(j, chloc);
        		}
    		}

L6024:
    		/* Après son forfait, le pirate s'enfuit vers son antre */
    		dloc[6] = chloc;
    		odloc[6] = chloc;
    		dseen[6] = false;
    		goto L6030;

L6025:
    		/* Cas spécial : Le joueur a trouvé presque tous les trésors. 
       		Le pirate se montre pour narguer sans forcément voler. */
    		mspeak(186); // "There are faint footsteps..."
    		move(gameObjet.chest, chloc);
    		move(gameObjet.messag, chloc2);
    		goto L6024;
		
    		// --- Attaque des nains ---
L6027:
    		/* Un nain (I < 6) est dans la pièce et prêt à attaquer. */
    		dtotal++; // On compte le nombre de nains présents
		
    		/* Si le nain n'a pas bougé ce tour-ci (il était déjà là), il attaque ! */
    		if (odloc[i] != dloc[i]) goto L6030;
		
    		attack++; // Nombre d'attaques subies ce tour-ci
    		
    		/* Si le couteau n'est pas déjà planté quelque part, 
       		le nain vise le lieu où se trouve le joueur. */
    		if (knfloc >= 0) knfloc = loc;
		
    		/* Calcul des chances d'être touché. 
       		La probabilité augmente avec DFLAG (l'agressivité des nains).
       		RAN(1000) < 95 * (DFLAG - 2) */
    		if ((rand() % 1000) < (95 * (dflag - 2))) {
        		stick++; // Un couteau a touché sa cible !
    		}

L6030:
    		/* Fin de la boucle sur les 6 nains */
    		continue;
    	}
		/* --- Phase de narration de l'attaque des nains --- */
	
    	if (dtotal == 0) goto L2000; // Pas de nains, on continue normalement
	
    	if (dtotal == 1) {
        	mspeak(4); // "There is a threatening little dwarf in the room with you!"
    	} else {
        	printf("\nThere are %d threatening little dwarves in the room with you.\n", dtotal);
    	}
	
    	/* Si aucune attaque n'a eu lieu ce tour-ci (ils viennent d'arriver) */
    	if (attack == 0) goto L2000;
	
    	/* Les nains deviennent plus agressifs après la première attaque */
    	if (dflag == 2) dflag = 3;
	
    	/* Si le joueur a triché (chargé une sauvegarde non autorisée), les nains sont furieux ! */
    	if (saved != -1) dflag = 20;
	
    	if (attack == 1) {
        	mspeak(5); // "One sharp nasty knife is thrown at you!"
        	k = 52;    // Index de base pour les messages de réussite/échec
    	} else {
        	printf("\n%d of them throw knives at you!\n", attack);
        	k = 6;     // Index de base alternatif
    	}
	
    	/* --- Le joueur a-t-il été touché ? --- */
L82:
    	if (stick > 1) {
        	printf("\n%d of them get you!\n", stick);
    	} else {
        	// Affiche le message de réussite (K+1) ou d'échec (K+0)
        	mspeak(k + stick);
    	}
	
    	/* Si le joueur n'a pas été touché (stick == 0), il survit pour ce tour */
    	if (stick == 0) goto L2000;
	
    	/* --- Gestion de la mort --- */
L84:
    	oldlc2 = loc; // On mémorise le lieu du décès
    	goto L99;     // Direction la routine de fin ou de résurrection   
    	/* (Ici viendra le code où le pirate vous vole effectivement vos objets) */
L2000:
    	/* Si LOC est 0, le joueur est mort ou dans un état indéfini */
    	if (loc == 0) goto L99;
	
    	/* Choix de la description : Courte (STEXT) ou Longue (LTEXT) */
    	kk = stext[loc];
	
    	/* On affiche la description longue si :
       	1. C'est la Nième visite (ABB % ABBNUM == 0)
       	2. Ou si la description courte n'existe pas (KK == 0) */
    	if ((abb[loc] % abbnum == 0) || kk == 0) {
        	kk = ltext[loc];
    	}
	
    	/* Gestion de l'obscurité */
    	if (forced(loc) || !dark(0)) {
        	goto L2001;
    	}
	
    	/* Si on est dans le noir total */
    	if (wzdark && pct(35)) {
        	/* Un événement fatal peut arriver dans le noir (ex: tomber dans une fosse) */
        	goto L90; 
    	}
    	
    	/* Message 16 : "It is now quite dark. If you proceed you will likely fall into a pit." */
    	kk = rtext[16];

L2001:
    	/* Détail amusant : si vous transportez l'ours, il y a un message spécial */
    	if (toting(gameObjet.bear)) {
        	mspeak(141); // "You are being followed by a very large, tame bear."
    	}
	
    	/* Affichage de la description choisie */
    	speak(kk);
    	k = 1;
	
    	/* Si le lieu est "FORCED", on ne demande pas d'action, on saute au Label 8 
       	qui gère les déplacements automatiques. */
    	if (forced(loc)) goto L8;
	
    	/* Événement aléatoire : Le souffle de vent dans la fissure (Lieu 33) */
    	if (loc == 33 && pct(25) && !closng) {
        	mspeak(8); // "There is a sudden puff of wind that blows out your lamp!"
    	}
    	
    	/* --- Affichage des objets présents dans le lieu --- */
    	if (dark(0)) goto L2012; // On ne voit rien dans le noir
	
    	abb[loc]++; // On incrémente le compteur de visites pour ce lieu
    	
    	i = atloc[loc]; // On récupère le premier objet de la liste chaînée

L2004:
    	if (i == 0) goto L2012; // Plus d'objets à afficher
    	
    	obj = i;
    	if (obj > 100) obj = obj - 100; // Gestion des objets "fixes"
	
    	/* Cas spécial des marches (STEPS) : si on porte la pépite (NUGGET),
       	on ne décrit pas les marches (souvent pour éviter la répétition). */
    	if (obj == gameObjet.steps && toting(gameObjet.nugget)) goto L2008;
	
    	/* --- Gestion du score et des trésors ---
       	Si PROP est négatif, c'est que le joueur voit le trésor pour la première fois. */
    	if (prop[obj] >= 0) goto L2006;
	
    	if (closed) goto L2008; // Si la grotte est fermée, on ne compte plus rien
	
    	/* On active le trésor en passant sa propriété à 0 (valeur par défaut) */
    	prop[obj] = 0;

    	/* Exceptions historiques : Le tapis et la chaîne commencent à 1 
       	car ils ont un état initial particulier (Dragon/Ours). */
    	if (obj == gameObjet.rug || obj == gameObjet.chain) prop[obj] = 1;
	
    	tally--; // Un trésor de moins à trouver dans la grotte !
	
    	/* Si les derniers trésors sont trop difficiles à trouver (TALLY == TALLY2),
       	le jeu réduit la batterie de la lampe (LIMIT) pour presser le joueur. */
    	if (tally == tally2 && tally != 0) {
        	if (limit > 35) limit = 35;
    	}
	
L2006:
    	/* Affichage de la description de l'objet via PSPEAK */
    	kk = prop[obj];
    	
    	/* Cas spécial pour les marches si elles sont à leur place fixe */
    	if (obj == gameObjet.steps && loc == fixed[gameObjet.steps]) kk = 1;
    	
    	pspeak(obj, kk);

L2008:
    	/* On passe à l'objet suivant dans la liste chaînée de la pièce */
    	i = link[i];
    	goto L2004;
L2009:
    	k = 54; // Message par défaut : "Un certain temps passe..." ou "Rien ne se passe."

L2010:
    	spk = k;

L2011:
    	/* On affiche le message stocké dans SPK (généralement une réaction à une action) */
    	mspeak(spk);

L2012:
    	/* --- Réinitialisation pour la nouvelle commande --- */
    	verb = 0;       // On efface le verbe précédent
    	int oldobj = obj;   // On garde une trace du dernier objet manipulé (utile pour certains contextes)
    	obj = 0;        // On efface l'objet courant
    	
L2600:
		hint=0;
    	/* On boucle sur tous les indices disponibles (de 4 jusqu'à HNTMAX) */
    	for (hint = 4; hint <= hntmax; hint++) {
        	
        	/* Si l'indice a déjà été donné au joueur, on passe au suivant */
        	if (hinted[hint]) continue;
	
        	/* --- Logique du compteur de présence --- */
        	
        	/* Si le lieu actuel n'est pas lié à cet indice (via les bits de COND),
           	on réinitialise le compteur de temps passé (HINTLC) à -1. */
        	if (!bitset(loc, hint)) {
            	hintlc[hint] = -1;
        	}
	
        	/* On incrémente le compteur de temps passé dans la zone de l'indice */
        	hintlc[hint]++;
	
        	/* Si le compteur dépasse le seuil défini dans les données (HINTS[hint][0]),
           	on saute vers la section 40000 qui gère l'affichage de l'offre d'aide. */
        	if (hintlc[hint] >= hints[hint][0]) {
            	goto L40000;
        	}
L2602:    	/* Fin de la boucle des indices, on continue vers la lecture de la commande */
    		continue;
    	}
    	

		/* --- Gestion de la fermeture (Fin de jeu) --- */
    	if (!closed) goto L2605;
	
    	/* Cas particulier de l'huître : si elle est portée et non ouverte */
    	if (prop[gameObjet.oyster] < 0 && toting(gameObjet.oyster)) {
        	pspeak(gameObjet.oyster, 1);
    	}
	
    	/* Si la grotte est fermée, on ajuste la propriété des objets portés.
       	Cela empêche les descriptions automatiques des trésors tant qu'ils 
       	n'ont pas été manipulés spécifiquement dans cette phase. */
    	for (i = 1; i <= 100; i++) {
        	if (toting(i) && prop[i] < 0) {
            	prop[i] = -1 - prop[i];
        	}
    	}
	
L2605:
    	/* Mise à jour de l'état de noirceur pour le prochain tour */
    	wzdark = dark(0);
	
    	/* Si le couteau d'un nain était au sol mais que le joueur a bougé, 
       	le couteau disparaît (il est "ramassé" par le jeu ou perdu). */
    	if (knfloc > 0 && knfloc != loc) {
        	knfloc = 0;
    	}
	
    	/* On "secoue" le générateur de nombres aléatoires pour varier les plaisirs */
    	i = rand(); 
	
    	/* --- APPEL AU PARSER ---
       	Lecture de l'entrée utilisateur et découpage en deux mots (WD1, WD2).
       	WD1X et WD2X sont généralement les versions numériques (IDs) des mots. */
      	char wd1[20] = "";
		char wd2[20] = "";
		int wd1x = 0;
		int wd2x = 0;
    	getin(wd1, &wd1x, wd2, &wd2x);
    	
L2608:
    	/* --- La Machine d'État FOOBAR ---
       	Si FOOBAR est positif, il devient négatif. 
       	S'il est négatif (un mot a été sauté), il retombe à 0. */
    	foobar = (foobar > 0) ? -foobar : ((foobar < 0) ? 0 : 0);
	
    	/* Mode de maintenance secret (Easter Egg) */
    	if (turns == 0 && strcmp(wd1, "MAGIC") == 0 && strcmp(wd2, "MODE") == 0) {
        	maint(); 
    	}
	
    	turns++; // Un tour de plus !
	
    	/* Timeout pour la version de démonstration */
    	if (demo && turns >= short_game) goto L13000;
	
    	/* --- Système Anti-Triche (Désactivé ou simplifié ici) --- */
    	if (turns == 3) datime(&xxd, &xxt); // Enregistre l'heure de départ
    	if (turns == 45) {
        	datime(&yyd, &yyt);
        	// Si l'horloge n'a pas bougé entre le tour 3 et 45, le joueur triche !
        	if (xxd == yyd && xxt == yyt) saved = 0; 
    	}

L2609:
    	/* Gestion spéciale du verbe "SAY" */
    	if (verb == gameObjet.say && wd2[0] != '\0') verb = 0;
    	if (verb == gameObjet.say) goto L4090;
	
    	/* --- Les Timers de Fin de Jeu --- */
    	// Si tous les trésors sont trouvés (TALLY == 0) et qu'on est dans la grotte
    	if (tally == 0 && loc >= 15 && loc != 33) clock1--;
    	
    	if (clock1 == 0) goto L10000; // La grotte commence à fermer
    	
    	if (clock1 < 0) clock2--;     // La panique s'installe
    	
    	if (clock2 == 0) goto L11000; // Fermeture définitive !
	
    	/* --- Gestion de la Lampe --- */
    	if (prop[gameObjet.lamp] == 1) limit--; // La lampe est allumée, on consomme 1 tour de batterie
    	
    	// Si la batterie est faible (<= 30) mais qu'on a des piles neuves, on avertit le joueur
    	if (limit <= 30 && here(gameObjet.batter) && prop[gameObjet.batter] == 0 && here(gameObjet.lamp)) goto L12000;
    	if (limit == 0) goto L12400; // Plus de batterie !
    	if (limit < 0 && loc <= 8) goto L12600; // Mort de froid/perdu dehors dans le noir
    	if (limit <= 30) goto L12200; // Avertissement de batterie faible
	
L19999:
    	k = 43; // Message 43 : "Rien ne se passe." (Message par défaut)
    	if (liqloc(loc) == gameObjet.water) k = 70; // Message 70 : "Vos pieds sont mouillés."
	
    	/* --- Hacks syntaxiques et Easter Eggs --- */
    	if (strcmp(wd1, "ENTER") == 0 && (strcmp(wd2, "STREA") == 0 || strcmp(wd2, "WATER") == 0)) {
        	goto L2010; // On ne peut pas "entrer" dans l'eau
    	}
    	if (strcmp(wd1, "ENTER") == 0 && wd2[0] != '\0') goto L2800;
    	
    	// Hack pour "WATER PLANT" -> "POUR WATER"
    	if ((strcmp(wd1, "WATER") == 0 || strcmp(wd1, "OIL") == 0) &&
        	(strcmp(wd2, "PLANT") == 0 || strcmp(wd2, "DOOR") == 0)) {
        	// Si l'objet est présent, on force le 2ème mot à devenir un verbe
        	if (at(vocab(wd2, 1))) strcpy(wd2, "POUR"); 
    	}

L2610:
    	/* Hack de confort pour "WEST" */
    	if (strcmp(wd1, "WEST") == 0) {
        	iwest++;
        	if (iwest == 10) mspeak(17); // "Si vous préférez, tapez simplement W."
    	}

L2630:
    	/* --- L'Aiguillage Principal du Parser --- */
    	i = vocab(wd1, -1); // On cherche le premier mot dans le dictionnaire
    	
    	if (i == -1) goto L3000; // Mot inconnu ! "Je ne connais pas ce mot."
	
    	k = i % 1000;      // L'ID du mot (ex: 12)
    	int kq = (i / 1000) + 1; // La classe du mot (1 à 4)
	
    	/* Computed GOTO (Switch en C) pour rediriger selon la classe du mot */
    	switch (kq) {
        	case 1: goto L8;     // KQ=1 : Mot de mouvement (Nord, Sud, In...)
        	case 2: goto L5000;  // KQ=2 : Objet (Lampe, Clés...)
        	case 3: goto L4000;  // KQ=3 : Verbe/Action (Prendre, Lancer...)
        	case 4: goto L2010;  // KQ=4 : Mot spécial (Affiche un message générique)
        	default: bug(22);    // Erreur fatale du parser
    	}
    	
		/* GET SECOND WORD FOR ANALYSIS. */
L2800:
    	strcpy(wd1, wd2);
    	wd1x = wd2x;
    	wd2[0] = '\0';
    	wd2x = 0;
    	goto L2610;
	
		/* GEE, I DON'T UNDERSTAND. */
L3000:
    	/* En C, pas besoin de A5TOA1, on affiche directement la chaîne wd1 */
    	printf("\n SORRY, I DON'T KNOW THE WORD \"%s\"\n", wd1);
    	goto L2600;
    	
		/* ANALYSE A VERB. REMEMBER WHAT IT WAS, GO BACK FOR OBJECT IF SECOND WORD */
		/* UNLESS VERB IS "SAY", WHICH SNARFS ARBITRARY SECOND WORD. */
L4000:
    	verb = k;
    	spk = actspk[verb]; /* Supposant que actspk est un tableau */
	
    	if (wd2x != 0 && verb != gameObjet.say) goto L2800;
    	if (verb == gameObjet.say) obj = wd2x;
    	if (obj != 0) goto L4090;
	
		/* ANALYSE AN INTRANSITIVE VERB (IE, NO OBJECT GIVEN YET). */
L4080:
    	switch (verb) {
        	case 1:  goto L8010; // TAKE
        	case 2:  goto L8000; // DROP
        	case 3:  goto L8000; // SAY
        	case 4:  goto L8040; // OPEN
        	case 5:  goto L2009; // NOTHING
        	case 6:  goto L8040; // LOCK
        	case 7:  goto L9070; // ON
        	case 8:  goto L9080; // OFF
        	case 9:  goto L8000; // WAVE
        	case 10: goto L8000; // CALM
        	case 11: goto L2011; // WALK
        	case 12: goto L9120; // KILL
        	case 13: goto L9130; // POUR
        	case 14: goto L8140; // EAT
        	case 15: goto L9150; // DRINK
        	case 16: goto L8000; // RUB
        	case 17: goto L8000; // TOSS
        	case 18: goto L8180; // QUIT
        	case 19: goto L8000; // FIND
        	case 20: goto L8200; // INVENTORY
        	case 21: goto L8000; // FEED
        	case 22: goto L9220; // FILL
        	case 23: goto L9230; // BLAST
        	case 24: goto L8240; // SCORE
        	case 25: goto L8250; // FOO
        	case 26: goto L8260; // BRIEF
        	case 27: goto L8270; // READ
        	case 28: goto L8000; // BREAK
        	case 29: goto L8000; // WAKE
        	case 30: goto L8300; // SUSPEND
        	case 31: goto L8310; // HOUR
        	default: 
        		bug(23);
        		break;
    	}
	
	/* ANALYSE A TRANSITIVE VERB. */
L4090:
    	switch (verb) {
        	case 1:  goto L9010; // TAKE
        	case 2:  goto L9020; // DROP
        	case 3:  goto L9030; // SAY
        	case 4:  goto L9040; // OPEN
        	case 5:  goto L2009; // NOTHING
        	case 6:  goto L9040; // LOCK
        	case 7:  goto L9070; // ON
        	case 8:  goto L9080; // OFF
        	case 9:  goto L9090; // WAVE
        	case 10: goto L2011; // CALM
        	case 11: goto L2011; // WALK
        	case 12: goto L9120; // KILL
        	case 13: goto L9130; // POUR
        	case 14: goto L9140; // EAT
        	case 15: goto L9150; // DRINK
        	case 16: goto L9160; // RUB
        	case 17: goto L9170; // TOSS
        	case 18: goto L2011; // QUIT
        	case 19: goto L9190; // FIND
        	case 20: goto L9190; // INVENTORY
        	case 21: goto L9210; // FEED
        	case 22: goto L9220; // FILL
        	case 23: goto L9230; // BLAST
        	case 24: goto L2011; // SCORE
        	case 25: goto L2011; // FOO
        	case 26: goto L2011; // BRIEF
        	case 27: goto L9270; // READ
        	case 28: goto L9280; // BREAK
        	case 29: goto L9290; // WAKE
        	case 30: goto L2011; // SUSPEND
        	case 31: goto L2011; // HOUR
        	case 32: goto L9040; // UNLOCK
        	default: bug(24); 
        	break;
    	}

		/* ANALYSE AN OBJECT WORD. SEE IF THE THING IS HERE, WHETHER WE'VE GOT A VERB */
		/* YET, AND SO ON. OBJECT MUST BE HERE UNLESS VERB IS "FIND" OR "INVENT(ORY)" */
		/* (AND NO NEW VERB YET TO BE ANALYSED). WATER AND OIL ARE ALSO FUNNY... */

L5000:
    	obj = k;
    	if (fixed[k] != loc && !here(k)) goto L5100;

L5010:
    	if (wd2x != 0) goto L2800;
    	if (verb != 0) goto L4090;
    	
    	/* Demande au joueur quoi faire avec l'objet trouvé seul */
    	printf("\n WHAT DO YOU WANT TO DO WITH THE %s?\n", wd1);
    	goto L2600;
	
L5100:
    	/* Cas spécial de la grille (GRATE) */
    	if (k != gameObjet.grate) goto L5110;
    	if (loc == 1 || loc == 4 || loc == 7) k = gameObjet.dprssn;
    	if (loc > 9 && loc < 15) k = gameObjet.entrnc;
    	if (k != gameObjet.grate) goto L5010; // Retour à la vérification avec le nouveau K
	
L5110:
    	/* Cas spécial des nains (DWARF) */
    	if (k != gameObjet.dwarf) goto L5120;
    	for (int i = 1; i <= 5; i++) {
        	if (dloc[i] == loc && dflag >= 2) goto L5010;
    	}
	
L5120:
    	/* Liquides (eau/huile) dans la bouteille ou dans le lieu */
    	if ((liq(0) == k && here(gameObjet.bottle)) || k == liqloc(loc)) goto L5010;
    	
    	/* La plante (croissance) */
    	if (obj != gameObjet.plant || !at(gameObjet.plant2) || prop[gameObjet.plant2] == 0) goto L5130;
    	obj = gameObjet.plant2;
    	goto L5010;
	
L5130:
    	/* Le couteau (si lancé ici) */
    	if (obj != gameObjet.knife || knfloc != loc) goto L5140;
    	knfloc = -1;
    	spk = 116;
    	goto L2011;
	
L5140:
    	/* Les baguettes (ROD / ROD2) */
    	if (obj != gameObjet.rod || !here(gameObjet.rod2)) goto L5190;
    	obj = gameObjet.rod2;
    	goto L5010;
	
L5190:
    	/* Cas où l'objet n'a pas besoin d'être là (FIND ou INVENTORY) */
    	if ((verb == gameObjet.find || verb == gameObjet.invent) && wd2x == 0) goto L5010;
    	
    	/* Si on arrive ici, l'objet n'est vraiment pas là */
L5199:	printf("\n I SEE NO %s HERE.\n", wd1);
    	goto L2012;
    	
		/* FIGURE OUT THE NEW LOCATION */

L8:
    	kk = key[loc];
    	newloc = loc;
    	if (kk == 0) bug(26);
	
    	if (k == gameObjet.null) goto L2;    /* NULL : Retour à la boucle principale */
    	if (k == gameObjet.back) goto L20;   /* BACK : Gestion du retour en arrière */
    	if (k == gameObjet.look) goto L30;   /* LOOK : Redécrire le lieu */
    	if (k == gameObjet.cave) goto L40;   /* CAVE : Aller à l'entrée de la grotte */
	
    	oldlc2 = oldloc;
    	oldloc = loc;

L9:
    	int ll = abs(travel[kk]);
    	/* MOD(LL, 1000) == 1 est la destination par défaut si aucune autre ne matche */
    	if ((ll % 1000) == 1 || (ll % 1000) == k) goto L10;
    	
    	/* Si l'entrée est négative, c'est la fin de la liste pour ce lieu */
    	if (travel[kk] < 0) goto L50; 
    	
    	kk++;
    	goto L9;
	
L10:
    	ll = ll / 1000;
	
L11:
    	newloc = ll / 1000;
    	k = newloc % 100; /* Utilisé comme index d'objet pour les conditions */

    	if (newloc <= 300) goto L13;

    	/* Condition basée sur la propriété de l'objet (PROP) */
		if (prop[k] == (newloc / 100 - 3)) goto L12;
    
    	goto L16; /* <-- LIGNE MANQUANTE À AJOUTER : Succès, on valide le déplacement ! */

L12:
    	/* Si la condition échoue, on cherche la prochaine option de transport */
    	if (travel[kk] < 0) bug(25);
    	kk++;
    	newloc = abs(travel[kk]) / 1000;
    	if (newloc == ll) goto L12; /* On saute les entrées liées à la même destination */
    	ll = newloc;
    	goto L11;

L13:
    	if (newloc <= 100) goto L14;
    	
    	/* Condition de possession (TOTING) ou de présence (AT) */
    	if (toting(k) || (newloc > 200 && at(k))) goto L16;
    	goto L12;

L14:
    	/* Condition de probabilité (PCT) */
    	if (newloc != 0 && !pct(newloc)) goto L12;

L16:
    	/* Destination finale trouvée */
    	newloc = ll % 1000;
    	
    	if (newloc <= 300) goto L2; /* Déplacement standard */
    	if (newloc <= 500) goto L30000; /* Cas spéciaux (ex: traverser un gouffre) */
    	
    	/* Afficher un message spécial et rester sur place */
    	rspeak(newloc - 500);
    	newloc = loc;
    	goto L2;

		/* SPECIAL MOTIONS COME HERE. LABELLING CONVENTION: STATEMENT NUMBERS NNNXX */
		/* (XX=00-99) ARE USED FOR SPECIAL CASE NUMBER NNN (NNN=301-500). */
		
L30000:
    	newloc -= 300;
    	switch (newloc) {
        	case 1: goto L30100; // Case 301: Plover-Alcove
        	case 2: goto L30200; // Case 302
        	case 3: goto L30300; // Case 303
        	default: 
            	bug(20); 
            	break;
    	}
	
		/* TRAVEL 301. PLOVER-ALCOVE PASSAGE. CAN CARRY ONLY EMERALD. */
L30100:
    	/* La formule 99 + 100 - LOC permet de basculer entre 
       	le lieu 99 (Plover) et le lieu 100 (Alcove). */
    	newloc = 199 - loc;
	
    	/* On vérifie si on ne porte rien (holdng == 0) 
       	ou si on ne porte qu'un seul objet qui est l'émeraude. */
    	if (holdng == 0 || (holdng == 1 && toting(gameObjet.emrald))) {
        	goto L2;
    	}
	
    	/* Si les conditions ne sont pas remplies, on reste sur place 
       	et on affiche le message de "passage trop étroit". */
    	newloc = loc;
    	rspeak(117);
    	goto L2;
	
L30200:
    	/* Implémentation du cas 302 ici... */
    	goto L2;
	
		/* TRAVEL 302. PLOVER TRANSPORT. DROP THE EMERALD (ONLY USE SPECIAL TRAVEL IF */
		/* TOTING IT), SO HE'S FORCED TO USE THE PLOVER-PASSAGE TO GET IT OUT. HAVING */
		/* DROPPED IT, GO BACK AND PRETEND HE WASN'T CARRYING IT AFTER ALL. */

		/* TRAVEL 303. TROLL BRIDGE. */
L30300:
    	if (prop[gameObjet.troll] != 1) goto L30310;
	
    	/* Le Troll revient après que vous ayez traversé sans payer à nouveau */
    	pspeak(gameObjet.troll, 1);
    	prop[gameObjet.troll] = 0;
    	
    	/* On déplace les objets "virtuels" du troll pour bloquer le passage */
    	move(gameObjet.troll2, 0);
    	move(gameObjet.troll2 + 100, 0);
    	move(gameObjet.troll, plac[gameObjet.troll]);
    	move(gameObjet.troll + 100, fixd[gameObjet.troll]);
    	
    	/* On remet l'état du gouffre à la normale */
    	juggle(gameObjet.chasm);
    	newloc = loc;
    	goto L2;
	
L30310:
    	/* Calcul de l'autre côté du pont : PLAC(TROLL) + FIXD(TROLL) - LOC */
    	newloc = plac[gameObjet.troll] + fixd[gameObjet.troll] - loc;
    	
    	if (prop[gameObjet.troll] == 0) prop[gameObjet.troll] = 1;
    	
    	/* Si on ne porte pas l'ours, on traverse normalement */
    	if (!toting(gameObjet.bear)) goto L2;
    	
    	/* --- SCÉNARIO SPÉCIAL : TRAVERSÉE AVEC L'OURS --- */
    	rspeak(162);        /* Le pont s'effondre, l'ours effraie le troll ! */
    	prop[gameObjet.chasm] = 1;    /* Le pont est détruit (pont de cristal ou état) */
    	prop[gameObjet.troll] = 2;    /* Le troll s'enfuit définitivement */
    	
    	drop(gameObjet.bear, newloc); /* L'ours se retrouve de l'autre côté */
    	fixed[gameObjet.bear] = -1;   /* L'ours devient fixe/mort/bloqué */
    	prop[gameObjet.bear] = 3;     /* État spécifique de l'ours après le troll */
    	
    	/* Gestion des points de victoire (spices) */
    	if (prop[gameObjet.spices] < 0) tally2++;
    	
    	oldlc2 = newloc;
    	goto L99;           /* Vers la gestion de la mort ou de l'événement spécial */

		/* END OF SPECIALS. */
		
		/* HANDLE "GO BACK". LOOK FOR VERB WHICH GOES FROM LOC TO OLDLOC, OR TO OLDLC2 */
		/* IF OLDLOC HAS FORCED-MOTION. K2 SAVES ENTRY -> FORCED LOC -> PREVIOUS LOC. */
		
L20:
    	k = oldloc;
    	if (forced(k)) k = oldlc2;
    	oldlc2 = oldloc;
    	oldloc = loc;
    	int k2 = 0;
	
    	if (k != loc) goto L21;
    	rspeak(91); // "You can't get there from here."
    	goto L2;
	
L21:
    	kk = key[loc]; // Initialisation de l'itérateur sur la table travel pour le lieu actuel
    	/* On cherche dans la table de mouvement un verbe qui nous ramène à K */
L21_loop:
    	ll = (abs(travel[kk]) / 1000) % 1000;
    	if (ll == k) goto L25;
    	if (ll > 300) goto L22;
	
    	/* Cas complexe : le lieu LL est un mouvement forcé qui mène à K ? */
    	j = key[ll];
    	if (forced(ll) && ((abs(travel[j]) / 1000) % 1000) == k) k2 = kk;

L22:
    	if (travel[kk] < 0) goto L23;
    	kk++;
    	goto L21_loop;
	
L23:
    	kk = k2;
    	if (kk != 0) goto L25;
    	rspeak(140); // "I don't definitely remember where you were."
    	goto L2;
	
L25:
    	/* On a trouvé le verbe (K) qui mène à la destination souhaitée */
    	k = abs(travel[kk]) % 1000;
    	kk = key[loc];
    	goto L9; // On repart vers la logique de déplacement standard (bloc 9)

		/* LOOK. CAN'T GIVE MORE DETAIL. PRETEND IT WASN'T DARK... */

L30:
    	if (detail < 3) rspeak(15); // "Sorry, but I am not allowed to give more detail."
    	detail++;
    	wzdark = false;
    	abb[loc] = 0; // Force la description longue au prochain tour
    	goto L2;

		/* CAVE. DIFFERENT MESSAGES DEPENDING ON WHETHER ABOVE GROUND. */

L40:
    	/* Si on est à l'extérieur (LOC < 8), on affiche le message 57 ("I don't know where the cave is") */
    	if (loc < 8) rspeak(57);
    	/* Si on est déjà dans la grotte (LOC >= 8), on affiche le message 58 ("I'm at my limit...") */
    	if (loc >= 8) rspeak(58);
    	goto L2;

		/* NON-APPLICABLE MOTION. VARIOUS MESSAGES DEPENDING ON WORD GIVEN. */

L50:
    	spk = 12; // Message par défaut : "I don't know how to apply that word here."
    	
    	/* Directions spécifiques (ex: ramper, monter, descendre) qui ne mènent nulle part */
    	if (k >= 43 && k <= 50) spk = 9;
    	if (k == 29 || k == 30) spk = 9;
    	
    	/* Mots liés à l'eau ou au courant */
    	if (k == 7 || k == 36 || k == 37) spk = 10;
    	
    	/* Entrer ou sortir */
    	if (k == 11 || k == 19) spk = 11;
    	
    	/* Cas où l'utilisateur essaie de "trouver" ou voir l'"inventaire" via un mouvement */
    	if (verb == gameObjet.find || verb == gameObjet.invent) spk = 59;
    	
    	/* Objets spécifiques ou directions comme "traverser" */
    	if (k == 62 || k == 65) spk = 42;
    	
    	/* Cas particulier (souvent lié au pont ou au stream) */
    	if (k == 17) spk = 80;
    	
    	rspeak(spk);
    	goto L2;
		/* "YOU'RE DEAD, JIM." */

L90:
    	/* Chute dans un puits ou mort subite */
    	rspeak(23); // "You fell into a pit and broke every bone in your body!"
    	oldlc2 = loc;

		/* OKAY, HE'S DEAD. LET'S GET ON WITH IT. */

L99:
    	/* Si la grotte est en train de fermer (Endgame), la mort est définitive */
    	if (closng) goto L95;

    	/* Demande de réincarnation : YES(msg_offre, msg_acceptation, msg_refus) */
    	yea = yes(81 + numdie * 2, 82 + numdie * 2, 54);
    	numdie++;

    	/* Trop de morts (MAXDIE) ou refus du joueur */
    	if (numdie == maxdie || !yea) goto L20000;

    	/* Réincarnation : on vide la bouteille (eau et huile) */
    	place[gameObjet.water] = 0;
    	place[gameObjet.oil] = 0;

    	/* Si on portait la lampe, on l'éteint */
    	if (toting(gameObjet.lamp)) prop[gameObjet.lamp] = 0;

    	/* On lâche tous les objets possédés à l'endroit du dernier lieu sûr (OLDLC2) */
    	/* La boucle tourne à l'envers (100 vers 1) pour gérer l'ordre Bird/Cage */
    	for (int j = 1; j <= 100; j++) {
        	int i = 101 - j;
        	if (!toting(i)) continue;
	
        	int k = oldlc2;
        	/* Cas spécial : la lampe est téléportée à l'extérieur (Lieu 1) */
        	if (i == gameObjet.lamp) k = 1;
L98:       	
        	drop(i, k);
    	}

    	/* Le joueur réapparaît à l'intérieur du bâtiment (Lieu 3) */
    	loc = 3;
    	oldloc = loc;
    	goto L2000; // Retour au début du tour

		/* HE DIED DURING CLOSING TIME. NO RESURRECTION. TALLY UP A DEATH AND EXIT. */

L95:
    	/* Message : "It is now too late for reincarnation..." */
    	rspeak(131);
    	numdie++;
    	goto L20000;

		/* ROUTINES FOR PERFORMING THE VARIOUS ACTION VERBS */

		/* RANDOM INTRANSITIVE VERBS COME HERE. CLEAR OBJ JUST IN CASE. */

L8000:
    	/* Le joueur a tapé un verbe sans objet, et le jeu ne peut pas deviner lequel. */
    	/* On affiche le mot suivi de "WHAT?" (ex: "EAT WHAT?") */
    	printf("\n %s WHAT?\n", wd1);
    	obj = 0;
    	goto L2600;

		/* CARRY (TAKE), NO OBJECT GIVEN YET. OK IF ONLY ONE OBJECT PRESENT. */

L8010:
    	/* Si aucun objet n'est ici (atloc[loc] == 0) 
       	ou s'il y a plus d'un objet (link[atloc[loc]] != 0), on demande "WHAT?" */
    	if (atloc[loc] == 0 || link[atloc[loc]] != 0) goto L8000;

    	/* Vérification de la présence de nains : s'il y a un nain, 
       	on ne peut pas deviner l'objet automatiquement. */
    	for (int i = 1; i <= 5; i++) {
        	if (dloc[i] == loc && dflag >= 2) goto L8000;
    	}
L8012:
    	/* Un seul objet est présent et aucun nain ne gêne : on sélectionne l'objet. */
    	obj = atloc[loc];
    	/* On continue vers la routine de ramassage transitive (L9010) */

		/* CARRY AN OBJECT. SPECIAL CASES FOR BIRD AND CAGE. LIQUIDS ALSO SPECIAL. */

L9010:
    	/* Si on porte déjà l'objet, on affiche le message par défaut (déjà possédé) */
    	if (toting(obj)) goto L2011;
	
    	spk = 25; // "You are already carrying it!" ou message de succès par défaut.
    	
    	/* Cas impossibles : plante enracinée, ours enchaîné, ou chaîne cadenassée */
    	if (obj == gameObjet.plant && prop[gameObjet.plant] <= 0) spk = 115;
    	if (obj == gameObjet.bear && prop[gameObjet.bear] == 1)   spk = 169;
    	if (obj == gameObjet.chain && prop[gameObjet.bear] != 0)  spk = 170;
    	
    	/* Si l'objet est fixe (rochers, murs, etc.) */
    	if (fixed[obj] != 0) goto L2011;
	
    	/* --- GESTION DES LIQUIDES --- */
    	if (obj != gameObjet.water && obj != gameObjet.oil) goto L9017;
    	
    	/* Si le liquide est ici et qu'il est dans la bouteille */
    	if (here(gameObjet.bottle) && liq(0) == obj) goto L9018;
    	
    	/* Sinon, on essaie de prendre la bouteille elle-même pour avoir le liquide */
    	obj = gameObjet.bottle;
    	if (toting(gameObjet.bottle) && prop[gameObjet.bottle] == 1) goto L9220; // Remplir la bouteille
    	if (prop[gameObjet.bottle] != 1) spk = 105; // "Your bottle is already full."
    	if (!toting(gameObjet.bottle))   spk = 104; // "You have nothing in which to carry it."
    	goto L2011;
	
L9018:
    	obj = gameObjet.bottle;

L9017:
    	/* Vérification de la limite de l'inventaire (7 objets max) */
    	if (holdng < 7) goto L9016;
    	rspeak(92); // "You can't carry any more. You'll have to drop something."
    	goto L2012;
	
L9016:
    	/* --- CAS SPÉCIAL : L'OISEAU (BIRD) --- */
    	if (obj != gameObjet.bird) goto L9014;
    	if (prop[gameObjet.bird] != 0) goto L9014;
    	
    	/* L'oiseau a peur de la baguette magique (ROD) */
    	if (!toting(gameObjet.rod)) goto L9013;
    	rspeak(26); // "The bird is frightened by the rod and you can't catch it."
    	goto L2012;
	
L9013:
    	/* Il faut la cage pour attraper l'oiseau */
    	if (toting(gameObjet.cage)) goto L9015;
    	rspeak(27); // "You can catch the bird, but you cannot carry it."
    	goto L2012;
	
L9015:
    	prop[gameObjet.bird] = 1; // L'oiseau est maintenant dans la cage
	
L9014:
    	/* Si on prend l'oiseau, on prend la cage (et vice-versa) */
    	if ((obj == gameObjet.bird || obj == gameObjet.cage) && prop[gameObjet.bird] != 0) {
        	carry(gameObjet.bird + gameObjet.cage - obj, loc);
    	}
    	
    	carry(obj, loc);
    	
    	/* Si on prend la bouteille, le liquide à l'intérieur est aussi "porté" */
    	k = liq(0);
    	if (obj == gameObjet.bottle && k != 0) place[k] = -1;
    	
    	goto L2009; // "OK"
    	
    	
		/* DISCARD OBJECT. "THROW" ALSO COMES HERE FOR MOST OBJECTS. */

L9020:
    	/* Si on a les deux baguettes, s'assurer qu'on manipule la bonne */
    	if (toting(gameObjet.rod2) && obj == gameObjet.rod && !toting(gameObjet.rod)) obj = gameObjet.rod2;
    	
    	/* Si on ne porte pas l'objet, on ne peut pas le poser */
    	if (!toting(obj)) goto L2011;
	
    	/* --- CAS SPÉCIAL : L'OISEAU VS LE SERPENT --- */
    	if (obj != gameObjet.bird || !here(gameObjet.snake)) goto L9024;
    	rspeak(30); // "The little bird attacks the green snake..."
    	if (closed) goto L19000; // Si la grotte ferme, événement spécial
    	dstroy(gameObjet.snake);
    	prop[gameObjet.snake] = 1; // Le serpent est chassé (utilisé par TRAVEL)
    	goto L9021;
	
L9021:
    	/* Logique commune pour jeter l'objet */
    	k = liq(0);
    	if (k == obj) obj = gameObjet.bottle; // Si on veut "jeter" l'eau, on manipule la bouteille
    	if (obj == gameObjet.bottle && k != 0) place[k] = 0; // Le liquide disparaît (posé au sol = perdu)
    	
    	/* Si on pose la cage et que l'oiseau est dedans, l'oiseau sort */
    	if (obj == gameObjet.cage && prop[gameObjet.bird] != 0) drop(gameObjet.bird, loc);
    	if (obj == gameObjet.bird) prop[gameObjet.bird] = 0;
    	
    	drop(obj, loc);
    	goto L2012;

L9024:
    	/* --- CAS SPÉCIAL : PIÈCES ET AUTOMATE (VENDING MACHINE) --- */
    	if (obj != gameObjet.coins || !here(gameObjet.vend)) goto L9025;
    	dstroy(gameObjet.coins);
    	drop(gameObjet.batter, loc); // L'automate donne des piles
    	pspeak(gameObjet.batter, 0); // "Fresh batteries are here."
    	goto L2012;

L9025:
    	/* --- CAS SPÉCIAL : L'OISEAU VS LE DRAGON --- */
    	if (obj != gameObjet.bird || !at(gameObjet.dragon) || prop[gameObjet.dragon] != 0) goto L9026;
    	rspeak(154); // "The bird attacks the dragon... and is eaten."
    	dstroy(gameObjet.bird);
    	prop[gameObjet.bird] = 0;
    	if (place[gameObjet.snake] == plac[gameObjet.snake]) tally2++;
    	goto L2012;
	
L9026:
    	/* --- CAS SPÉCIAL : L'OURS VS LE TROLL --- */
    	if (obj != gameObjet.bear || !at(gameObjet.troll)) goto L9027;
    	rspeak(163); // "The bear lumbers toward the troll, who flees!"
    	move(gameObjet.troll, 0);
    	move(gameObjet.troll + 100, 0);
    	move(gameObjet.troll2, plac[gameObjet.troll]);
    	move(gameObjet.troll2 + 100, fixd[gameObjet.troll]);
    	juggle(gameObjet.chasm);
    	prop[gameObjet.troll] = 2;
    	goto L9021;
	
L9027:
    	/* --- CAS SPÉCIAL : LE VASE MING --- */
    	if (obj == gameObjet.vase && loc != plac[gameObjet.pillow]) goto L9028;
    	rspeak(54); // "OK" (Le vase est posé sans dommage sur le coussin)
    	goto L9021;
	
L9028:
    	/* Le vase se brise s'il n'y a pas de coussin (PILLOW) */
    	prop[gameObjet.vase] = 2; // État "brisé"
    	if (at(gameObjet.pillow)) prop[gameObjet.vase] = 0; // Sécurité si coussin présent
    	pspeak(gameObjet.vase, prop[gameObjet.vase] + 1);
    	if (prop[gameObjet.vase] != 0) fixed[gameObjet.vase] = -1; // Le vase brisé ne peut plus être ramassé
    	goto L9021;
    	
		/* SAY. ECHO WD2 (OR WD1 IF NO WD2). MAGIC WORDS OVERRIDE. */

L9030:
    	/* On récupère le mot à répéter. Si WD2 est vide, on prend WD1. */
    	/* En C, on suppose que WD1 et WD2 sont déjà des chaînes de caractères. */
    	const char* word_to_say = (wd2x != 0) ? wd2 : wd1;
	
    	/* On vérifie si le mot dit est un mot magique via le vocabulaire. */
    	/* Le second argument -1 dans vocab() indique une recherche globale. */
    	i = vocab(word_to_say, -1);
	
    	/* Mots magiques typiques : 62=XYZZY, 65=PLUGH, 71=PLOVER, 2025=FEE FIE... */
    	if (i == 62 || i == 65 || i == 71 || i == 2025) goto L9035;
	
    	/* Sinon, on fait simplement l'écho du mot entre guillemets. */
    	/* Le format FORTRAN /' OKAY, "', 20A1 ajoute un saut de ligne. */
    	printf("\n OKAY, \"%s\"\n", word_to_say);
    	goto L2012;

L9035:
    	/* C'est un mot magique : on réinitialise WD2 et OBJ pour que le moteur */
    	/* de commandes traite WD1 comme l'action principale. */
    	wd2x = 0;
    	obj = 0;
    	goto L2630; // Retour à l'analyseur pour exécuter le mot magique
	
		/* LOCK, UNLOCK, NO OBJECT GIVEN. ASSUME VARIOUS THINGS IF PRESENT. */
	
L8040:
    	spk = 28; // Message par défaut : "There is nothing here with a lock!"
    	
    	/* Priorité 1 : Les mollusques (Clam/Oyster) */
    	if (here(gameObjet.clam))   obj = gameObjet.clam;
    	if (here(gameObjet.oyster)) obj = gameObjet.oyster;
    	
    	/* Priorité 2 : Les passages (Door/Grate) */
    	if (at(gameObjet.door))     obj = gameObjet.door;
    	if (at(gameObjet.grate))    obj = gameObjet.grate;
    	
    	/* Cas particulier : Si un objet a été trouvé mais qu'il y a AUSSI 
       	une chaîne ici, c'est ambigu. On demande alors "WHAT?" */
    	if (obj != 0 && here(gameObjet.chain)) goto L8000;
    	
    	/* Priorité 3 : La chaîne (si rien d'autre n'a été trouvé) */
    	if (here(gameObjet.chain))  obj = gameObjet.chain;
    	
    	/* Si après tout cela obj est toujours 0, on affiche le message spk (28) */
    	if (obj == 0) goto L2011;
    	
    	/* Si on a trouvé un objet, on continue vers la routine transitive (9040) */

		/* LOCK, UNLOCK OBJECT. SPECIAL STUFF FOR ING CLAM/OYSTER AND FOR CHAIN. */

L9040:
    	/* Les mollusques sont traités à part (ils ne s'ouvrent pas avec des clés) */
    	if (obj == gameObjet.clam || obj == gameObjet.oyster) goto L9046;
	
    	/* Définition des messages d'erreur par défaut selon l'objet */
    	if (obj == gameObjet.door) spk = 111; // "The door is extremely rusty..."
    	if (obj == gameObjet.door && prop[gameObjet.door] == 1) spk = 54; // "OK" (déjà ouverte)
    	if (obj == gameObjet.cage) spk = 32; // "It has no lock."
    	if (obj == gameObjet.keys) spk = 55; // "You can't unlock the keys."
    	
    	/* Grille et Chaîne partagent le message 31 ("You have no keys!") par défaut */
    	if (obj == gameObjet.grate || obj == gameObjet.chain) spk = 31;

    	/* Si ce n'est pas un objet verrouillable avec des clés, ou si on n'a pas les clés */
    	if (spk == 31 && !toting(gameObjet.keys)) goto L2011;
	
    	/* Cas de la chaîne (traité plus loin) */
    	if (obj == gameObjet.chain) goto L9048;
	
    	/* --- GESTION DE LA GRILLE (GRATE) --- */
    	
    	/* Si la grotte est en train de fermer (CLOSNG) */
    	if (!closng) goto L9043;
    	
    	k = 130; // "You can't quit now!" (ou message lié à la fermeture)
    	if (!panic) clock2 = 15; // On accélère la fin si le joueur essaie de sortir
    	panic = true;
    	goto L2010;

		/* DEVERROUILLAGE ET OUVERTURE DE "GRATE" */
L9043:
    	/* --- GESTION DE LA GRILLE --- */
    	if (verb == 4) { // OPEN / UNLOCK (Les deux envoient le verbe 4)
        	if (prop[obj] == 1) { 
            	// Si la propriété est à 1, la grille est déjà ouverte
            	spk = 37; // "IT WAS ALREADY UNLOCKED."
        	} else { 
            	// Sinon, on l'ouvre
            	prop[obj] = 1;
            	spk = 36; // "THE GRATE IS NOW UNLOCKED."
        	}
    	}
    	else if (verb == 6) { // CLOSE / LOCK (Les deux envoient le verbe 6)
        	if (prop[obj] == 0) { 
            	// Si la propriété est à 0, la grille est déjà fermée
            	spk = 34; // "IT WAS ALREADY LOCKED."
        	} else { 
            	// Sinon, on la ferme
            	prop[obj] = 0;
            	spk = 35; // "THE GRATE IS NOW LOCKED."
        	}
    	}
    	
    	/* SYNC : Au cas où le moteur de déplacement utilise un ID fixe (3) */
    	prop[3] = prop[obj]; 
	
    	goto L2011;
		/* CLAM/OYSTER. */
L9046:
    	k = (obj == gameObjet.oyster) ? 1 : 0;
    	spk = 124 + k;
	
    	if (toting(obj))      spk = 120 + k; /* "You can't open it while holding it." */
    	if (!toting(gameObjet.tridnt)) spk = 122 + k; /* "You don't have anything strong enough." */
    	if (verb == gameObjet.lock)     spk = 61;      /* "What?" */
	
    	/* Si toutes les conditions sont réunies (spk est resté à 124) */
    	if (spk != 124) goto L2011;
	
    	dstroy(gameObjet.clam);
    	drop(gameObjet.oyster, loc);
    	drop(gameObjet.pearl, 105); /* La perle est déposée au lieu 105 */
    	goto L2011;

		/* CHAIN. */
L9048:
    	if (verb == gameObjet.lock) goto L9049; /* Routine pour verrouiller (non fournie ici) */
	
    	spk = 171; /* Message de succès par défaut */
    	if (prop[gameObjet.bear] == 0)  spk = 41; /* "There is no-one here to untie." */
    	if (prop[gameObjet.chain] == 0) spk = 37; /* "It's already unlocked." */
	
    	if (spk != 171) goto L2011;
	
    	/* On déverrouille la chaîne */
    	prop[gameObjet.chain] = 0;
    	fixed[gameObjet.chain] = 0;
	
    	/* Si l'ours n'est pas "mort/sacrifié" (prop 3), il devient "amical/libre" (prop 2) */
    	if (prop[gameObjet.bear] != 3) prop[gameObjet.bear] = 2;
    	
    	/* On ajuste FIXED pour savoir si l'ours peut bouger ou non */
    	fixed[gameObjet.bear] = 2 - prop[gameObjet.bear]; 
    	
    	goto L2011;
    	
/* LOCKING THE CHAIN. */
L9049:
    	spk = 172; /* Message de succès : "The chain is now locked." */
    	
    	/* Si la chaîne est déjà verrouillée (prop != 0) */
    	if (prop[gameObjet.chain] != 0) spk = 34; /* "It was already locked." */
    	
    	/* Si la chaîne n'est pas ici (on ne peut pas verrouiller ce qui n'est pas là) */
    	if (loc != plac[gameObjet.chain]) spk = 173; /* "There is nothing here to which the chain can be locked." */
    	
    	/* Si une erreur a été détectée, on affiche le message spk */
    	if (spk != 172) goto L2011;
	
    	/* --- SUCCÈS --- */
    	prop[gameObjet.chain] = 2; /* État verrouillé */
    	
    	/* Si on portait la chaîne, on la force à être déposée au sol */
    	if (toting(gameObjet.chain)) drop(gameObjet.chain, loc);
    	
    	/* On rend l'objet fixe (on ne peut plus le ramasser tant qu'il est verrouillé) */
    	fixed[gameObjet.chain] = -1;
    	
    	goto L2011;
	
		/* LIGHT LAMP */
L9070:
    	/* On vérifie si la lampe est présente (ici ou dans l'inventaire) */
    	if (!here(gameObjet.lamp)) goto L2011;
	
    	spk = 184; /* Message : "Your lamp is now out of fuel." (Piles mortes) */
    	
    	/* Si LIMIT est négatif, les piles sont épuisées, on ne peut plus l'allumer */
    	if (limit < 0) goto L2011;
	
    	/* --- ALLUMAGE RÉUSSI --- */
    	prop[gameObjet.lamp] = 1; /* État 1 : Allumée */
    	
    	rspeak(39); /* "Your lamp is now on." */
	
    	/* Si le joueur était dans le noir (WZDARK), on retourne au début du tour (L2000)
       	pour ré-afficher la description du lieu maintenant qu'il y a de la lumière. */
    	if (wzdark) goto L2000;
	
    	/* Sinon, on continue normalement */
    	goto L2012;
    	
		/* LAMP OFF */
L9080:
    	/* On vérifie si la lampe est là (dans l'inventaire ou au sol) */
    	if (!here(gameObjet.lamp)) goto L2011;
	
    	/* --- EXTINCTION --- */
    	prop[gameObjet.lamp] = 0; /* État 0 : Éteinte */
    	
    	rspeak(40); /* "Your lamp is now off." */
	
    	/* Si l'endroit devient sombre (DARK(0) vérifie la pièce actuelle sans la lampe)
       	on avertit le joueur du danger imminent. */
    	if (dark(0)) rspeak(16); /* "It is now pitch dark. If you proceed you will likely fall into a pit." */
	
    	goto L2012;

		/* WAVE. NO EFFECT UNLESS WAVING ROD AT FISSURE. */
L9090:
    	/* Vérification de possession de l'objet (ou de la seconde baguette ROD2) */
    	if (!toting(obj) && (obj != gameObjet.rod || !toting(gameObjet.rod2))) {
        	spk = 29; /* "You aren't carrying it!" */
    	}
	
    	/* Conditions pour que la magie opère :
       	1. L'objet doit être la ROD.
       	2. On doit être à la fissure (AT(FISSUR)).
       	3. On doit porter l'objet.
       	4. La grotte ne doit pas être en train de fermer (CLOSNG). */
    	if (obj != gameObjet.rod || !at(gameObjet.fissur) || !toting(obj) || closng) {
        	goto L2011;
    	}
	
    	/* --- EFFET MAGIQUE --- */
    	/* On inverse l'état du pont (0 devient 1, 1 devient 0) */
    	prop[gameObjet.fissur] = 1 - prop[gameObjet.fissur];
	
    	/* On affiche le message correspondant au nouvel état.
       	Le calcul 2 - prop[fissur] sélectionne le bon message dans advent.dat :
       	- Si prop=1 (pont présent) -> message 1
       	- Si prop=0 (pont absent) -> message 2 */
    	pspeak(gameObjet.fissur, 2 - prop[gameObjet.fissur]);
	
    	goto L2012;

		/* ATTACK. ASSUME TARGET IF UNAMBIGUOUS. "THROW" ALSO LINKS HERE. */

L9120:
    	/* Étape 1 : Chercher si un nain hostile est présent dans la pièce */
    	int i_dwarf = 0;
    	for (int i = 1; i <= 5; i++) {
        	if (dloc[i] == loc && dflag >= 2) {
            	i_dwarf = i; /* On mémorise qu'un nain est là */
            	break;       /* Équivalent du GOTO 9122 */
        	}
    	}

L9122:
    	/* Si un objet est déjà spécifié (ex: le joueur a tapé "ATTACK BIRD"), 
       	on saute toute l'étape de déduction */
    	if (obj != 0) goto L9124;
	
    	/* Étape 2 : Déduction de la cible (Ennemis) */
    	/* On utilise une astuce mathématique : obj = obj * 100 + cible.
       	Si plusieurs ennemis sont là, 'obj' dépassera 100, signalant une ambiguïté. */
    	if (i_dwarf != 0) obj = gameObjet.dwarf;
    	if (here(gameObjet.snake))  obj = obj * 100 + gameObjet.snake;
    	if (at(gameObjet.dragon) && prop[gameObjet.dragon] == 0) obj = obj * 100 + gameObjet.dragon;
    	if (at(gameObjet.troll))    obj = obj * 100 + gameObjet.troll;
    	if (here(gameObjet.bear) && prop[gameObjet.bear] == 0)   obj = obj * 100 + gameObjet.bear;
    	
    	if (obj > 100) goto L8000; /* "ATTACK WHAT?" (Trop d'ennemis) */
    	if (obj != 0)  goto L9124; /* Un seul ennemi trouvé, on passe à l'attaque ! */
	
    	/* Étape 3 : Déduction de la cible (Autres objets attaquables) */
    	/* On ne peut pas attaquer l'oiseau en jetant (THROW) une hache/objet dessus. */
    	if (here(gameObjet.bird) && verb != gameObjet.throw) obj = gameObjet.bird;
    	
    	/* Les palourdes et huîtres sont traitées de la même manière pour l'attaque */
    	if (here(gameObjet.clam) || here(gameObjet.oyster)) obj = obj * 100 + gameObjet.clam;
    	
    	if (obj > 100) goto L8000; /* Ambiguïté entre oiseau et coquillage */
	
L9124:
    	/* --- RÉSOLUTION SPÉCIFIQUE : L'OISEAU --- */
    	if (obj != gameObjet.bird) goto L9125;
    	
    	spk = 137; /* "You can't catch the bird, so you can't beat it to death." */
    	if (closed) goto L2011; /* Si la grotte ferme, on ne peut pas le tuer */
    	
    	/* Tuer l'oiseau est une mauvaise idée... */
    	dstroy(gameObjet.bird); 
    	prop[gameObjet.bird] = 0;
    	
    	/* Si le serpent bloque toujours le passage, tuer l'oiseau donne un malus de score */
    	if (place[gameObjet.snake] == plac[gameObjet.snake]) tally2++;
    	
    	spk = 45; /* "The little bird is now dead. Its body disappears." */

L9125:
    	/* --- RÉSOLUTION GÉNÉRALE --- */
    	if (obj == 0)      spk = 44;  /* "There is nothing here to attack." */
    	if (obj == gameObjet.clam || obj == gameObjet.oyster) spk = 150; /* "The shell is very strong..." */
    	if (obj == gameObjet.snake)  spk = 46;  /* "Attacking the snake both doesn't work and is very dangerous." */
    	
    	if (obj == gameObjet.dwarf)  spk = 49;  /* "You attack a little dwarf, but he dodges out of the way." */
    	if (obj == gameObjet.dwarf && closed) goto L19000; /* Cas de mort spéciale pendant la fermeture */
    	
    	if (obj == gameObjet.dragon) spk = 167; /* "You strike the dragon, but it just looks at you..." */
    	if (obj == gameObjet.troll)  spk = 157; /* "Trolls are close relatives with the rocks..." */
    	
    	/* Pour l'ours, le message d'échec varie s'il est sauvage ou apprivoisé */
    	if (obj == gameObjet.bear)   spk = 165 + (prop[gameObjet.bear] + 1) / 2;
	
    	/* ATTENTION : Le comportement par défaut.
       	Si la cible n'est PAS le dragon, OU si le dragon est déjà vaincu (prop != 0), 
       	on affiche le message d'erreur (spk). 
       	Mais si on attaque un DRAGON VIVANT, la condition est fausse et le programme 
       	"tombe" vers la suite (qui posera la question "With what? Your bare hands?"). */
    	if (obj != gameObjet.dragon || prop[gameObjet.dragon] != 0) goto L2011;

		/* --- FUN STUFF FOR DRAGON. IF HE INSISTS ON ATTACKING IT, WIN! --- */
	
    	/* "With what? Your bare hands?" */
    	rspeak(49);
    	verb = 0;
    	obj = 0;
	
    	/* On récupère la réponse du joueur (YES/NO) */
    	getin(wd1, &wd1x, wd2, &wd2x);
	
    	/* IF(WD1.NE.'Y'.AND.WD1.NE.'YES') GOTO 2608 */
    	if (strcmp(wd1, "Y") != 0 && strcmp(wd1, "YES") != 0) {
        	goto L2608;
    	}
	
    	/* Le joueur a répondu OUI : Victoire ! */
    	pspeak(gameObjet.dragon, 1);
    	prop[gameObjet.dragon] = 2; // Le dragon est mort
    	prop[gameObjet.rug] = 0;    // Le tapis devient ramassable
	
    	/* Calcul du nouveau lieu central K (Moyenne des deux côtés du dragon) */
    	k = (plac[gameObjet.dragon] + fixd[gameObjet.dragon]) / 2;
	
    	/* On supprime les instances secondaires (fixes) du dragon et du tapis */
    	move(gameObjet.dragon + 100, -1);
    	move(gameObjet.rug + 100, 0);
	
    	/* On déplace le corps du dragon et le tapis vers le nouveau lieu fusionné */
    	move(gameObjet.dragon, k);
    	move(gameObjet.rug, k);
	
    	/* DO 9126 OBJ=1,100 : On vide les deux anciennes pièces vers la nouvelle */
    	for (obj = 1; obj <= 100; obj++) {
        	/* IF(PLACE(OBJ).EQ.PLAC(DRAGON).OR.PLACE(OBJ).EQ.FIXD(DRAGON)) */
        	if (place[obj] == plac[gameObjet.dragon] || place[obj] == fixd[gameObjet.dragon]) {
            	move(obj, k);
        	}
    	}
L9126:
	
    	/* On téléporte le joueur au milieu de la carcasse */
    	loc = k;
    	k = gameObjet.null; // On annule tout mouvement en cours
    	goto L8;         // On saute au rendu de la description du lieu
		
		/* POUR. IF NO OBJECT, OR OBJECT IS BOTTLE, ASSUME CONTENTS OF BOTTLE. */
		/* SPECIAL TESTS FOR POURING WATER OR OIL ON PLANT OR RUSTY DOOR. */
		
L9130:
    	/* Si l'objet est la bouteille ou non spécifié, on prend son contenu */
    	if (obj == gameObjet.bottle || obj == 0) obj = liq(0);
    	
    	/* Si on n'a rien à verser (bouteille vide) */
    	if (obj == 0) goto L8000;
    	
    	/* On doit porter le liquide (donc la bouteille) */
    	if (!toting(obj)) goto L2011;
	
    	spk = 78; /* "You can't pour that." */
    	if (obj != gameObjet.oil && obj != gameObjet.water) goto L2011;
	
    	/* On vide la bouteille */
    	prop[gameObjet.bottle] = 1; 
    	place[obj] = 0;
    	
    	spk = 77; /* "Your bottle is now empty." */
	
    	/* Si on n'est ni à la plante, ni à la porte, on s'arrête au message générique */
    	if (!(at(gameObjet.plant) || at(gameObjet.door))) goto L2011;
	
    	/* --- CAS DE LA PORTE --- */
    	if (at(gameObjet.door)) goto L9132;
	
    	/* --- CAS DE LA PLANTE --- */
    	spk = 112; /* "The plant has nothing to say, but you can hear its joy." (ou message d'huile) */
    	if (obj != gameObjet.water) goto L2011;
	
    	/* La plante boit l'eau */
    	pspeak(gameObjet.plant, prop[gameObjet.plant] + 1);
    	
    	/* Cycle de croissance : 0 (petite), 2 (moyenne), 4 (géante) */
    	/* MOD(PROP+2, 6) fait boucler la taille si on continue de l'arroser */
    	prop[gameObjet.plant] = (prop[gameObjet.plant] + 2) % 6;
    	
    	/* Synchronisation de l'objet secondaire (le haut de la plante) */
    	prop[gameObjet.plant2] = prop[gameObjet.plant] / 2;
    	
    	k = gameObjet.null;
    	goto L8; /* Retour au rendu du lieu pour voir la plante grandir */
	
L9132:
    	/* On réinitialise la porte à l'état "rouillé" (0) par défaut */
    	prop[gameObjet.door] = 0;
	
    	/* Si le liquide utilisé est de l'huile (OIL), on change l'état à 1 (huilée) */
    	if (obj == gameObjet.oil) prop[gameObjet.door] = 1;
	
    	/* Choix du message via l'arithmétique des index :
       	113 -> "The water makes the door even rustier!" 
       	114 -> "The oil has freed the door, it can now be opened." */
    	spk = 113 + prop[gameObjet.door];
	
    	/* On saute vers la routine de sortie de message standard */
    	goto L2011;
    	
	/* EAT. INTRANSITIVE: ASSUME FOOD IF PRESENT, ELSE ASK WHAT. */
L8140:
    	/* Si la nourriture n'est pas ici (ou portée), on demande "QUOI ?" */
    	if (!here(gameObjet.food)) goto L8000;
	
		/* Cas où l'objet à manger est confirmé comme étant la nourriture */
L8142:
    	dstroy(gameObjet.food);     /* La nourriture est consommée et disparaît */
    	spk = 72;         /* "Thank you, it was delicious!" */
    	goto L2011;
	
		/* TRANSITIVE: FOOD OK, SOME THINGS LOSE APPETITE, REST ARE RIDICULOUS. */
L9140:
    	/* Si le joueur a explicitement désigné la nourriture */
    	if (obj == gameObjet.food) goto L8142;
	
    	/* Si le joueur tente de manger une créature vivante */
    	if (obj == gameObjet.bird || obj == gameObjet.snake || obj == gameObjet.clam || obj == gameObjet.oyster ||
        	obj == gameObjet.dwarf || obj == gameObjet.dragon || obj == gameObjet.troll || obj == gameObjet.bear) {
        	spk = 71;     /* "You have a sudden loss of appetite." */
    	}
	
    	/* Pour tout autre objet ridicule (manger une hache, un rocher...), 
       	spk garde sa valeur par défaut (souvent "Don't be ridiculous!") 
       	définie avant d'entrer dans ce bloc. */
    	goto L2011;
    	
		/* DRINK. IF NO OBJECT, ASSUME WATER AND LOOK FOR IT HERE. */
		/* IF WATER IS IN THE BOTTLE, DRINK THAT, ELSE MUST BE AT A WATER LOC. */
		
L9150:
    	/* Si aucun objet n'est précisé, on vérifie si on peut boire ici. */
    	/* On échoue (GOTO 8000) si :
       	1. Le lieu n'est pas une source d'eau (LIQLOC(LOC) != WATER)
       	2. ET la bouteille ne contient pas d'eau OU n'est pas là. */
    	if (obj == 0 && liqloc(loc) != gameObjet.water && (liq(0) != gameObjet.water || !here(gameObjet.bottle))) {
        	goto L8000;
    	}
	
    	/* Si on a précisé un objet mais que ce n'est pas de l'eau */
    	if (obj != 0 && obj != gameObjet.water) {
        	spk = 110; /* "You can't drink that!" */
    	}
	
    	/* Si on a une erreur (110) OU que la bouteille ne contient pas d'eau 
       	OU qu'elle n'est pas ici, on sort. 
       	Note : Boire à la source ne vide pas la bouteille. */
    	if (spk == 110 || liq(0) != gameObjet.water || !here(gameObjet.bottle)) {
        	goto L2011;
    	}
	
    	/* --- CAS OÙ ON BOIT DANS LA BOUTEILLE --- */
    	prop[gameObjet.bottle] = 1;  /* La bouteille devient vide */
    	place[gameObjet.water] = 0;  /* Le liquide "eau" est retiré de l'inventaire */
    	spk = 74;          /* "The water is extremely refreshing." */
    	goto L2011;
	
		/* RUB. YIELDS VARIOUS SNIDE REMARKS. */
L9160:
    	/* Clin d'œil à Aladin : frotter la lampe ne sert à rien ici. */
    	if (obj != gameObjet.lamp) {
        	spk = 76;      /* "Peculiar. Nothing happens." */
    	}
    	/* Si c'est la lampe, spk garde sa valeur par défaut (souvent 76 aussi 
       	ou un message ironique). */
    	goto L2011;

		/* THROW. SAME AS DISCARD UNLESS AXE. THEN SAME AS ATTACK EXCEPT IGNORE BIRD, */
		/* AND IF DWARF IS PRESENT THEN ONE MIGHT BE KILLED. (ONLY WAY TO DO SO!) */
		/* AXE ALSO SPECIAL FOR DRAGON, BEAR, AND TROLL. TREASURES SPECIAL FOR TROLL. */

L9170:
    	/* Gestion des baguettes (ROD/ROD2) */
    	if (toting(gameObjet.rod2) && obj == gameObjet.rod && !toting(gameObjet.rod)) obj = gameObjet.rod2;
    	
    	/* On ne peut pas jeter ce qu'on ne porte pas */
    	if (!toting(obj)) goto L2011;
	
    	/* Cas spécial : Trésor jeté au Troll (ID entre 50 et MAXTRS) */
    	if (obj >= 50 && obj <= maxtrs && at(gameObjet.troll)) goto L9178;
	
    	/* Cas spécial : Nourriture jetée à l'ours */
    	if (obj == gameObjet.food && here(gameObjet.bear)) goto L9177;
	
    	/* Si l'objet n'est pas la hache, on se replie sur la routine DROP (9020) */
    	if (obj != gameObjet.axe) goto L9020;
	
    	/* --- LOGIQUE DE LA HACHE (AXE) --- */
	
    	/* On cherche si un nain est présent pour lui lancer la hache dessus */
    	for (i = 1; i <= 5; i++) {
        	if (dloc[i] == loc) goto L9172;
    	}
	
    	/* Si pas de nain, on vérifie les autres grandes créatures */
    	spk = 152; /* "The axe misses and lands on the floor." */
    	if (at(gameObjet.dragon) && prop[gameObjet.dragon] == 0) goto L9175;
    	
    	spk = 158; /* "The troll catches the axe and throws it back..." (ou message d'échec) */
    	if (at(gameObjet.troll)) goto L9175;
    	
    	if (here(gameObjet.bear) && prop[gameObjet.bear] == 0) goto L9176;
	
    	/* Si rien de tout ça, on traite le jet comme une attaque générale */
    	obj = 0;
    	goto L9120;
	
L9172:
    	/* Un nain est présent ! On définit le message de tentative de meurtre */
    	spk = 48; /* "You killed a little dwarf." (Le calcul de probabilité vient juste après) */
    	
	/* --- SUITE DE LA LOGIQUE DU LANCER DE HACHE SUR LE NAIN --- */
	
    	/* IF SAVED NOT = -1, HE BYPASSED THE "START" CALL. */
    	/* Le jeu vérifie si on a triché ou si le hasard (1 chance sur 3) échoue */
    	if (ran(3) == 0 || saved != -1) goto L9175;
	
    	/* --- LE NAIN EST TUÉ --- */
    	dseen[i] = false;    /* Le nain n'est plus "vu" */
    	dloc[i] = 0;         /* Il est retiré de la carte */
    	spk = 47;            /* "You killed a little dwarf." */
    	dkill = dkill + 1;   /* Incrément du compteur de nains tués */
	
    	/* Si c'est le tout premier nain que vous tuez, le message est plus épique */
    	if (dkill == 1) spk = 149; /* "You killed a little dwarf. The body vanishes..." */
	
L9175:
    	/* Affichage du message (mort ou échec selon la valeur de SPK) */
    	rspeak(spk);
	
    	/* Quoi qu'il arrive, la hache est maintenant au sol dans la pièce */
    	drop(gameObjet.axe, loc);
	
    	/* Rafraîchissement de la description du lieu */
    	k = gameObjet.null;
    	goto L8;
    	
		/* THIS'LL TEACH HIM TO THROW THE AXE AT THE BEAR! */
L9176:
    	spk = 164;          /* "The axe misses and lands near the bear where you can't get at it." */
    	drop(gameObjet.axe, loc);     /* La hache tombe au sol... */
    	fixed[gameObjet.axe] = -1;    /* ... mais devient impossible à ramasser ! */
    	prop[gameObjet.axe] = 1;      /* Change l'état de la hache */
    	juggle(gameObjet.bear);       /* Force la mise à jour de la présence de l'ours dans l'inventaire des objets du lieu */
    	goto L2011;

		/* BUT THROWING FOOD IS ANOTHER STORY. */
L9177:
    	obj = gameObjet.bear;         /* On change la cible de l'action vers l'ours */
    	goto L9210;         /* On saute directement à la routine du verbe FEED (Nourrir) */

L9178:
    	spk = 159;          /* "The troll catches your treasure and scurries away out of sight." */
    	
    	/* SNARF A TREASURE FOR THE TROLL. */
    	drop(obj, 0);       /* L'objet (le trésor) est envoyé au lieu 0 (détruit/disparu) */
    	
    	/* Le Troll quitte les lieux (ses deux côtés du pont) */
    	move(gameObjet.troll, 0);
    	move(gameObjet.troll + 100, 0);
    	
    	/* TROLL2 apparaît à la place du Troll original */
    	drop(gameObjet.troll2, plac[gameObjet.troll]);
    	drop(gameObjet.troll2 + 100, fixd[gameObjet.troll]);
    	
    	juggle(gameObjet.chasm);      /* Met à jour le pont/gouffre maintenant que le troll n'est plus là */
    	goto L2011;

		/* QUIT. INTRANSITIVE ONLY. VERIFY INTENT AND EXIT IF THAT'S WHAT HE WANTS. */
L8180:
    	/* La fonction yes() affiche le message 22 ("Do you really want to quit?")
       	et gère la lecture de la réponse (OUI/NON). Les paramètres 54 sont les
       	messages de confirmation ou de relance selon la version. */
    	gaveup = yes(22, 54, 54);
	
L8185:
    	/* Si le joueur a répondu oui, on saute à la fameuse routine 20000 (calcul du score) */
    	if (gaveup) goto L20000;
    	
    	/* Sinon, on annule et on retourne à la boucle principale du tour */
    	goto L2012;

/* FIND. MIGHT BE CARRYING IT, OR IT MIGHT BE HERE. ELSE GIVE CAVEAT. */
L9190:
    	/* Conditions pour lesquelles l'objet est considéré "ici" :
       	1. L'objet physique est là (AT(OBJ))
       	2. L'objet est un liquide contenu dans la bouteille qui est là
       	3. L'objet (souvent copié dans K juste avant) est le liquide naturel du lieu (LIQLOC) */
    	if (at(obj) || (liq(0) == obj && at(gameObjet.bottle)) || k == liqloc(loc)) {
        	spk = 94; /* "I believe what you want is right here with you." */
    	}
	
    	/* Cas spécifique : on cherche un nain. On vérifie le tableau des nains. */
    	for (i = 1; i <= 5; i++) {
L9192:      	if (dloc[i] == loc && dflag >= 2 && obj == gameObjet.dwarf) {
            	spk = 94; /* Le nain est bien là */
        	}
    	}
		/* L9192 est intégré à la boucle for en C */
			
    	/* Si la grotte est en train de se fermer, la magie s'estompe */
    	if (closed) spk = 138; /* "I can't tell where it is." (Ou équivalent de fin de jeu) */
	
    	/* La condition la plus évidente écrase les précédentes si elle est vraie */
    	if (toting(obj)) spk = 24; /* "You already have it!" */
	
    	/* spk contiendra le message le plus pertinent, ou un message par défaut 
       	("I can only tell you what you see...") si aucune condition n'est remplie. */
    	goto L2011;

/* INVENTORY. IF OBJECT, TREAT SAME AS FIND. ELSE REPORT ON CURRENT BURDEN. */
L8200:
    	spk = 98; /* Message par défaut : "You are currently holding nothing." */
	
    	/* On boucle sur tous les objets possibles (de 1 à 100) */
    	for (int i = 1; i <= 100; i++) {
        	/* Cas particuliers : 
           	- L'ours (BEAR) ne se liste pas normalement (on ne le met pas dans sa poche !)
           	- On ignore tout ce que l'on ne porte pas (TOTING) */
        	if (i == gameObjet.bear || !toting(i)) continue;
	
        	/* Si c'est le premier objet trouvé, on affiche l'en-tête */
        	if (spk == 98) {
            	rspeak(99); /* "You are currently holding the following:" */
        	}
	
        	/* Affichage du nom de l'objet */
        	blklin = false;  /* Désactive le saut de ligne automatique si nécessaire */
        	pspeak(i, -1);  /* Affiche la description courte de l'objet i */
        	blklin = true;   /* Réactive le saut de ligne */
	
        	/* On met spk à 0 pour indiquer qu'on a trouvé au moins un objet */
        	spk = 0;
    	}

		/* L8201 CONTINUE */
L8201:
    	/* Cas spécial de l'ours apprivoisé qui nous suit */
    	if (toting(gameObjet.bear)) {
        	spk = 141; /* "You are being followed by a very large, tame bear." */
    	}
	
    	/* Si spk est toujours à 98, rspeak l'affichera (rien dans l'inventaire).
       	Si spk est à 0, rspeak ne fera rien.
       	Si spk est à 141, il affichera le message de l'ours. */
    	goto L2011;

		/* FEED. IF BIRD, NO SEED. SNAKE, DRAGON, TROLL: QUIP. */
		/* IF DWARF, MAKE HIM MAD. BEAR, SPECIAL. */

L9210:
    	if (obj != gameObjet.bird) goto L9212;
    	/* L'oiseau ne mange pas de graines (seeds) dans ce jeu */
    	spk = 100; /* "It's not hungry (it's merely pinin' for the fjords)." */
    	goto L2011;

L9212:
    	/* Cas du serpent, du dragon ou du troll */
    	if (obj != gameObjet.snake && obj != gameObjet.dragon && obj != gameObjet.troll) goto L9213;
    	
    	spk = 102; /* "There's nothing here it wants to eat (except, perhaps, you)." */
    	
    	/* Si le dragon est déjà mort, il ne mange plus rien */
    	if (obj == gameObjet.dragon && prop[gameObjet.dragon] != 0) spk = 110;
    	
    	/* Le troll a une réponse spécifique */
    	if (obj == gameObjet.troll) spk = 182; /* "Trolls learn quickly that the only thing for free is trouble." */
    	
    	/* Cas tragique du serpent : si vous essayez de le nourrir avec l'oiseau... */
    	if (obj != gameObjet.snake || closed || !here(gameObjet.bird)) goto L2011;
    	
    	spk = 101; /* "The snake has now devoured your bird." */
    	dstroy(gameObjet.bird);
    	prop[gameObjet.bird] = 0;
    	tally2++; /* Malus de score pour avoir sacrifié l'oiseau */
    	goto L2011;

L9213:
    	/* Cas du nain */
    	if (obj != gameObjet.dwarf) goto L9214;
    	if (!here(gameObjet.food)) goto L2011;
    	
    	spk = 103; /* "You fool, dwarves eat only coals and gold!" (ou message irritant) */
    	dflag = dflag + 1; /* Le nain s'énerve et devient plus agressif */
    	goto L2011;

L9214:
    	/* Cas de l'ours */
    	if (obj != gameObjet.bear) goto L9215;
    	
    	if (prop[gameObjet.bear] == 0) spk = 102; /* L'ours est sauvage, il ne veut que vous */
    	if (prop[gameObjet.bear] == 3) spk = 110; /* L'ours est déjà mort (si cela arrive) */
    	
    	if (!here(gameObjet.food)) goto L2011;
    	
    	/* --- ACTION : NOURRIR L'OURS --- */
    	dstroy(gameObjet.food);
    	prop[gameObjet.bear] = 1;  /* L'ours devient apprivoisé (Tame Bear) */
    	
    	/* Libération de la hache : si elle était coincée près de l'ours sauvage, 
       	elle redeviendra ramassable. */
    	fixed[gameObjet.axe] = 0;
    	prop[gameObjet.axe] = 0;
    	
    	spk = 168; /* "The bear eagerly devours your food and becomes your friend." */
    	goto L2011;

L9215:
    	/* Tout autre objet (manger un rocher ?) */
    	spk = 14; /* "Don't be ridiculous!" */
    	goto L2011;
		
		/* FILL. BOTTLE MUST BE EMPTY, AND SOME LIQUID AVAILABLE. (VASE IS NASTY.) */

L9220:
    	/* Cas spécial du vase : "VASE IS NASTY" */
    	if (obj == gameObjet.vase) goto L9222;
	
    	/* Si l'objet n'est ni spécifié (0), ni la bouteille, on ne peut pas le remplir */
    	if (obj != 0 && obj != gameObjet.bottle) goto L2011;
	
    	/* Si l'objet n'est pas spécifié et qu'on n'a pas la bouteille ici */
    	if (obj == 0 && !here(gameObjet.bottle)) goto L8000;
	
    	spk = 107; /* "Your bottle is now full of water." (Valeur par défaut) */
	
    	/* Vérifications d'erreurs en cascade : */
    	/* 1. Y a-t-il du liquide ici ? */
    	if (liqloc(loc) == 0) spk = 106; /* "There is nothing here with which to fill the bottle." */
    	
    	/* 2. La bouteille est-elle déjà pleine ? */
    	if (liq(0) != 0) spk = 105;      /* "Your bottle is already full." */
	
    	/* Si une erreur a été détectée (spk n'est plus 107), on sort */
    	if (spk != 107) goto L2011;
	
    	/* --- ACTION : REMPLIR LA BOUTEILLE --- */
    	/* Calcul de l'état (prop) de la bouteille selon le liquide local.
       	La formule MOD(COND(LOC),4)/2*2 est une astuce pour basculer entre 
       	l'état "Eau" et l'état "Huile" dans les bits de condition du lieu. */
    	prop[gameObjet.bottle] = (cond[loc] % 4) / 2 * 2;
    	
    	k = liq(0); /* On récupère l'ID du liquide (WATER ou OIL) */
	
    	/* Si on porte la bouteille, le liquide est marqué comme "porté" (-1) */
    	if (toting(gameObjet.bottle)) place[k] = -1;
	
    	/* Si c'était de l'huile, on change le message de succès */
    	if (k == gameObjet.oil) spk = 108; /* "Your bottle is now full of oil." */
    	
    	goto L2011;

L9222:
    	/* --- LE PIÈGE DU VASE --- */
    	spk = 29; /* "Your bottle is now full of water." (Message ironique ou erroné) */
    	
    	/* S'il n'y a pas d'eau ici */
    	if (liqloc(loc) == 0) spk = 144; /* "There is nothing here with which to fill the vase." */
    	
    	/* Si pas d'eau OU si on ne porte pas le vase (on ne peut pas remplir un vase au sol) */
    	if (liqloc(loc) == 0 || !toting(gameObjet.vase)) goto L2011;
	
    	/* Si on essaie de remplir le vase d'eau... CATASTROPHE ! */
    	rspeak(145);        /* "The sudden change in temperature has shattered the vase!" */
    	prop[gameObjet.vase] = 2;     /* État : Brisé */
    	fixed[gameObjet.vase] = -1;   /* Devient un objet fixe (des débris au sol) */
    	
    	/* On saute vers la routine d'abandon d'objet (DROP) car on ne tient plus le vase */
    	goto L9021;
    	
    	/* BLAST. NO EFFECT UNLESS YOU'VE GOT DYNAMITE, WHICH IS A NEAT TRICK! */
L9230:
    	/* Le "blast" ne fonctionne que si la grotte est fermée et que 
       	le joueur possède la baguette de dynamite (ROD2). */
    	if (prop[gameObjet.rod2] < 0 || !closed) goto L2011;
	
    	bonus = 133; /* Message par défaut : "There is a deafening explosion..." */
    	
    	/* Si le joueur est au dépôt principal (LOC 115) */
    	if (loc == 115) bonus = 134; 
    	
    	/* Si la dynamite est présente ici */
    	if (here(gameObjet.rod2)) bonus = 135;
	
    	rspeak(bonus);
    	
    	/* L'explosion déclenche la fin immédiate et le calcul du score */
    	goto L20000;
	
		/* SCORE. GO TO SCORING SECTION, WHICH WILL RETURN TO 8241 IF SCORNG IS TRUE. */
L8240:
    	scorng = true;
    	goto L20000; /* On saute vers la routine de calcul */

		/* Retour de la routine 20000 si on demandait juste le score sans quitter */
L8241:
    	scorng = false;
    	printf("\nIf you were to quit now, you would score %d out of a possible %d.\n", score, mxscor);
	
    	/* On demande si le joueur veut vraiment s'arrêter là */
    	gaveup = yes(143, 54, 54); /* "Do you indeed wish to quit now?" */
    	goto L8185; /* Vers la sortie finale ou la reprise du jeu */
    	
		/* FEE FIE FOE FOO (AND FUM). ADVANCE TO NEXT STATE IF GIVEN IN PROPER ORDER. */
		/* LOOK UP WD1 IN SECTION 3 OF VOCAB TO DETERMINE WHICH WORD WE'VE GOT. */
		/* LAST WORD ZIPS THE EGGS BACK TO THE GIANT ROOM (UNLESS ALREADY THERE). */

L8250:
    	/* On cherche l'index du mot dans la section 3 du vocabulaire (les mots magiques) */
    	/* FEE=1, FIE=2, FOE=3, FOO=4 */
    	k = vocab(wd1, 3);
    	spk = 42; /* "Nothing happens." */
	
    	/* FOOBAR suit l'état de la progression :
       	Si FOOBAR=0, on attend FEE (K=1). 
       	Si FOOBAR=1, on attend FIE (K=2)...
       	La condition (FOOBAR == 1 - K) vérifie cette séquence. */
    	if (foobar == 1 - k) goto L8252;
	
    	/* Si on s'est trompé de mot en plein milieu de la formule */
    	if (foobar != 0) spk = 151; /* "What's the matter, can't you spell?" */
    	goto L2011;
	
L8252:
    	foobar = k; /* On avance l'état de la formule */
    	
    	/* Si on n'est pas encore au dernier mot (FOO), on continue juste le tour */
    	if (k != 4) goto L2009;
	
    	/* --- LA FORMULE EST COMPLÈTE (FOO) --- */
    	foobar = 0; /* On réinitialise l'état pour la prochaine fois */
	
    	/* Si l'œuf est déjà dans la salle du géant (PLAC(EGGS)), on ne fait rien */
    	if (place[gameObjet.eggs] == plac[gameObjet.eggs] || (toting(gameObjet.eggs) && loc == plac[gameObjet.eggs])) {
        	goto L2011;
    	}
	
    	/* --- CAS SPÉCIAL DU TROLL --- */
    	/* Si on a donné l'œuf au troll (place=0) et qu'il est parti (place=0),
       	le fait de récupérer l'œuf magiquement fait revenir le Troll ! */
    	if (place[gameObjet.eggs] == 0 && place[gameObjet.troll] == 0 && prop[gameObjet.troll] == 0) {
        	prop[gameObjet.troll] = 1;
    	}
	
    	/* Détermination du message de téléportation (K) :
       	K=2 : L'œuf disparaît de là où il était.
       	K=1 : L'œuf disparaît de vos mains.
       	K=0 : L'œuf apparaît ici (si vous êtes dans la salle du Géant). */
    	k = 2;
    	if (here(gameObjet.eggs)) k = 1;
    	if (loc == plac[gameObjet.eggs]) k = 0;
	
    	/* Téléportation physique de l'objet */
    	move(gameObjet.eggs, plac[gameObjet.eggs]);
    	
    	/* Message : "The golden eggs have vanished!" ou "The eggs are now here!" */
    	pspeak(gameObjet.eggs, k);
    	
    	goto L2012;
    	
		/* BRIEF. INTRANSITIVE ONLY. SUPPRESS LONG DESCRIPTIONS AFTER FIRST TIME. */
L8260:
    	spk = 156;    /* "Okay, from now on I'll only describe locations in full the first time you come to them." */
    	abbnum = 10000; /* Augmente le seuil d'abréviation pour que les descriptions soient courtes */
    	detail = 3;   /* Niveau de détail réduit */
    	goto L2011;
	
		/* READ. MAGAZINES IN DWARVISH, MESSAGE WE'VE SEEN, AND . . . OYSTER? */
L8270:
    	/* Si plusieurs objets lisibles sont là, on combine leurs IDs pour créer 
       	un "objet inconnu" qui forcera le saut vers L8000 (demander "Quoi ?") */
    	if (here(gameObjet.magzin)) obj = gameObjet.magzin;
    	if (here(gameObjet.tablet)) obj = obj * 100 + gameObjet.tablet;
    	if (here(gameObjet.messag)) obj = obj * 100 + gameObjet.messag;
    	
    	/* Cas spécial de l'huître dans le End Game (quand la grotte est fermée) */
    	if (closed && toting(gameObjet.oyster)) obj = gameObjet.oyster;
	
    	/* Si OBJ > 100 (plusieurs objets trouvés), OBJ == 0 (aucun), ou s'il fait noir */
    	if (obj > 100 || obj == 0 || dark(0)) goto L8000;

L9270:
    	/* Vérification de la lumière au moment de lire */
    	if (dark(0)) goto L5190;
	
    	if (obj == gameObjet.magzin) spk = 190; /* "I'm afraid you can't read dwarvish." */
    	if (obj == gameObjet.tablet) spk = 196; /* "Congratulations on bringing such a heavy object this far." (Ironie) */
    	if (obj == gameObjet.messag) spk = 191; /* "This is not the message, it is merely a replacement." */
	
    	/* --- LE MYSTÈRE DE L'HUÎTRE --- */
    	/* Si on a déjà eu l'indice pour l'huître */
    	if (obj == gameObjet.oyster && hinted[2] && toting(gameObjet.oyster)) spk = 194; /* "It says: 'IT IS NOW SAFE TO CLOSE THE OYSTER'." */
	
    	/* Si c'est l'huître mais qu'on n'a pas encore l'indice, et qu'on est en fin de jeu */
    	if (obj != gameObjet.oyster || hinted[2] || !toting(gameObjet.oyster) || !closed) goto L2011;
	
    	/* Le jeu propose de donner un indice contre des points */
    	hinted[2] = yes(192, 193, 54); /* "Are you having trouble opening the oyster?" */
    	goto L2012;
    	
	/* BREAK. ONLY WORKS FOR MIRROR IN REPOSITORY AND, OF COURSE, THE VASE. */
L9280:
    	if (obj == gameObjet.mirror) spk = 148; /* "It is too far up for you to reach." (Default) */
    
    	/* Si c'est le vase et qu'il n'est pas encore brisé (prop 0) */
    	if (obj == gameObjet.vase && prop[gameObjet.vase] == 0) goto L9282;

    	/* Si ce n'est pas le miroir OU si la grotte n'est pas encore fermée */
    	if (obj != gameObjet.mirror || !closed) goto L2011;

	    /* --- CAS SPÉCIAL : LE MIROIR DANS LE REPOSITORY (FIN DE JEU) --- */
    	rspeak(197); /* "You strike the mirror a mighty blow, and it shatters into..." */
    	goto L19000; /* La routine 19000 gère généralement une fin tragique ou un événement majeur */

L9282:
    	/* --- DESTRUCTION DU VASE --- */
    	spk = 198; /* "You have shattered the vase. Happy now?" */
    	if (toting(gameObjet.vase)) drop(gameObjet.vase, loc);
    
   		prop[gameObjet.vase] = 2;   /* État : Brisé */
    	fixed[gameObjet.vase] = -1; /* Les débris ne peuvent plus être ramassés */
    	goto L2011;

		/* WAKE. ONLY USE IS TO DISTURB THE DWARVES. */
L9290:
    	/* Réveiller les nains ne fonctionne que pendant le End Game (CLOSED) */
    	if (obj != gameObjet.dwarf || !closed) goto L2011;

	    /* Réveiller un nain endormi dans le dépôt est une très mauvaise idée */
    	rspeak(199); /* "You wake the dwarf! He's not happy. He summons his friends..." */
    	goto L19000; /* Vers une fin de partie abrupte (mort du joueur) */
    	
		/* SUSPEND. OFFER TO EXIT LEAVING THINGS RESTARTABLE, BUT REQUIRING A DELAY */
		/* BEFORE RESTARTING (SO CAN'T SAVE THE WORLD BEFORE TRYING SOMETHING RISKY). */
		/* UPON RESTARTING, SETUP=-1 CAUSES RETURN TO 8305 TO PICK UP AGAIN. */
		
L8300:
    	spk = 201; /* "I'm sorry, I can't suspend the game right now." (Default/Demo) */
    
    	/* On ne peut pas sauvegarder en mode démonstration */
    	if (demo) goto L2011;

L8302:
		/* Message expliquant la latence (souvent 30 ou 60 minutes) */
    	printf("\nI can suspend your adventure for you so that you can resume later, but");
    	printf("\nyou will have to wait at least %d minutes before continuing.\n", latncy);
	
    	/* On demande confirmation (Message 200: "Shall I do it?") */
    	if (!yes(200, 54, 54)) goto L2012;
	
    	/* On enregistre la date et l'heure actuelle pour vérifier le délai plus tard */
    	datime(&saved, &savet);
    	
    	/* SETUP = -1 est le drapeau qui indique au démarrage suivant 
       	qu'il faut sauter directement en 8305 (restauration) */
    	setup = -1;
	
    	/* Sauvegarde physique sur disque et fermeture du programme */
    	ciao(); 

L8305:
    	/* --- POINT DE REPRISE (RESTART) --- */
    	/* La fonction START(0) réinitialise les variables et charge l'état sauvé */
    	yea = start(0);
    	setup = 3;  /* On repasse en mode jeu standard */
    	k = gameObjet.null;
    	goto L8;    /* On affiche le lieu où le joueur s'était arrêté */

		/* HOURS. REPORT CURRENT NON-PRIME-TIME HOURS. */
L8310:
    	mspeak(6);  /* Message d'en-tête sur les horaires */
    	hours();    /* Affiche les heures autorisées pour le jeu */
    	goto L2012;
    
		/* COME HERE IF HE'S BEEN LONG ENOUGH AT REQUIRED LOC(S) FOR SOME UNUSED HINT. */
		/* HINT NUMBER IS IN VARIABLE "HINT". BRANCH TO QUICK TEST FOR ADDITIONAL */
		/* CONDITIONS, THEN COME BACK TO DO NEAT STUFF. GOTO 40010 IF CONDITIONS ARE */
		/* MET AND WE WANT TO OFFER THE HINT. GOTO 40020 TO CLEAR HINTLC BACK TO ZERO, */
		/* 40030 TO TAKE NO ACTION YET. */

L40000:
    	/* GOTO (40400,40500,40600,40700,40800,40900)(HINT-3) */
    	/* Note : HINT commence à 4 pour ces indices (Cave, Bird, Snake, etc.) */
    	switch (hint - 3) {
        	case 1: goto L40400; /* Indice : Cave */
        	case 2: goto L40500; /* Indice : Bird */
        	case 3: goto L40600; /* Indice : Snake */
        	case 4: goto L40700; /* Indice : Maze */
        	case 5: goto L40800; /* Indice : Dark */
        	case 6: goto L40900; /* Indice : Witt */
        	default:
            	bug(27); /* Erreur interne si l'index est hors limite */
            	break;
    	}
	
L40010:
    	/* On arrive ici si les conditions spécifiques du switch ont été validées */
    	hintlc[hint] = 0;
    	
    	/* Demande au joueur s'il veut un indice (HINTS(HINT, 3) est la question) */
    	if (!yes(hints[hint][3], 0, 54)) goto L2602;
L40012:
    	/* Avertissement sur le coût en points */
    	printf("\nI am prepared to give you a hint, but it will cost you %d points.\n", hints[hint][2]);
	
    	/* Confirmation finale : HINTS(HINT, 4) est le message de l'indice lui-même */
    	hinted[hint] = yes(175, hints[hint][4], 54);
	
    	/* Si l'indice est accepté et que la lampe est faible (LIMIT > 30), 
       	on "offre" un peu de temps supplémentaire en proportion du coût de l'indice. */
    	if (hinted[hint] && limit > 30) {
        	limit = limit + 30 * hints[hint][2];
    	}

L40020:
    	/* On remet le compteur de présence à zéro pour cet indice */
    	hintlc[hint] = 0;

L40030:
    	/* Retour à la boucle principale (2602 est souvent le point de lecture de la commande suivante) */
    	goto L2602;
    	
		/* NOW FOR THE QUICK TESTS. SEE DATABASE DESCRIPTION FOR ONE-LINE NOTES. */
	
L40400:
    	/* Indice de la grille (GRATE) : Si la grille est fermée et qu'on n'a pas les clés */
    	if (prop[gameObjet.grate] == 0 && !toting(gameObjet.keys)) goto L40010;
    	goto L40020;
	
L40500:
    	/* Indice de l'oiseau (BIRD) : Si l'oiseau est là, qu'on porte la baguette (ROD) 
       	et qu'on vient d'essayer d'interagir avec l'oiseau (OLDOBJ) */
    	if (here(gameObjet.bird) && toting(gameObjet.rod) && oldobj == gameObjet.bird) goto L40010;
    	goto L40030;
	
L40600:
    	/* Indice du serpent (SNAKE) : Si le serpent est là mais pas l'oiseau (pour le chasser) */
    	if (here(gameObjet.snake) && !here(gameObjet.bird)) goto L40010;
    	goto L40020;

L40700:
    	/* Indice du labyrinthe (MAZE) : Si le lieu actuel et les deux précédents ne 
       	contiennent aucun objet (ATLOC == 0) et qu'on porte plus d'un objet. 
       	Cela signifie que le joueur tourne en rond sans laisser de traces. */
    	if (atloc[loc] == 0 && atloc[oldloc] == 0 && atloc[oldlc2] == 0 && holdng > 1) goto L40010;
    	goto L40020;

L40800:
    	/* Indice de l'obscurité / Puits (EMRALD/PYRAM) : 
       	Si on a trouvé l'émeraude mais pas encore la pyramide. */
    	if (prop[gameObjet.emrald] != -1 && prop[gameObjet.pyram] == -1) goto L40010;
    	goto L40020;
	
L40900:
    	/* Indice de Witt (Le message magique) : Toujours proposé si le délai est atteint. */
    	goto L40010;
    
		/* CAVE CLOSING AND SCORING */
		
		/* THESE SECTIONS HANDLE THE CLOSING OF THE CAVE. THE CAVE CLOSES "CLOCK1" */
		/* TURNS AFTER THE LAST TREASURE HAS BEEN LOCATED... */

L10000:
    	/* On verrouille la grille et on ferme la fissure (le pont de cristal disparaît) */
    	prop[gameObjet.grate] = 0;
    	prop[gameObjet.fissur] = 0;
	
    	/* On tue tous les nains et le pirate (on les retire de la carte) */
    	for (int i = 1; i <= 6; i++) {
        	dseen[i] = false;
L10010:     dloc[i] = 0;
    	}


    	/* Suppression du Troll : on déplace les deux côtés du pont vers le lieu 0 */
    	move(gameObjet.troll, 0);
    	move(gameObjet.troll + 100, 0);
	
    	/* On place le "Troll fantôme" (TROLL2) à la place pour bloquer/gérer le passage */
    	move(gameObjet.troll2, plac[gameObjet.troll]);
    	move(gameObjet.troll2 + 100, fixd[gameObjet.troll]);
	
    	/* On réorganise les objets du gouffre pour refléter l'absence du troll */
    	juggle(gameObjet.chasm);
	
    	/* Si l'ours n'est pas mort (prop 3), on le détruit proprement */
    	if (prop[gameObjet.bear] != 3) {
        	dstroy(gameObjet.bear);
    	}
	
    	/* On réinitialise les objets qui pourraient être "fixés" ou dans des états spéciaux */
    	/* La chaîne et la hache redeviennent des objets normaux et mobiles */
    	prop[gameObjet.chain] = 0;
    	fixed[gameObjet.chain] = 0;
    	prop[gameObjet.axe] = 0;
    	fixed[gameObjet.axe] = 0;
	
    	/* Affichage du message fatidique (129) : "The sepulchral voice intones..." */
    	rspeak(129);
	
    	/* On désactive l'horloge 1 et on active le mode "CLOSNG" */
    	clock1 = -1;
    	closng = true;
	
    	/* On retourne à la boucle principale pour attendre la réaction du joueur */
    	goto L19999;

	/* ONCE HE'S PANICKED, AND CLOCK2 HAS RUN OUT, WE COME HERE TO SET UP THE */
	/* STORAGE ROOM.  THE ROOM HAS TWO LOCS, HARDWIRED AS 115 (NE) AND 116 (SW). */

L11000:
    /* --- CONFIGURATION DU CÔTÉ NORD-EST (115) --- */
    	prop[gameObjet.bottle] = put(gameObjet.bottle, 115, 1);
    	prop[gameObjet.plant]  = put(gameObjet.plant, 115, 0);
    	prop[gameObjet.oyster] = put(gameObjet.oyster, 115, 0);
    	prop[gameObjet.lamp]   = put(gameObjet.lamp, 115, 0);
    	prop[gameObjet.rod]    = put(gameObjet.rod, 115, 0);
    	prop[gameObjet.dwarf]  = put(gameObjet.dwarf, 115, 0);
    	
    	/* Le joueur est transporté physiquement au lieu 115 */
    	loc = 115;
    	oldloc = 115;
    	newloc = 115;
	
    	/* LEAVE THE GRATE WITH NORMAL (NON-NEGATIVE) PROPERTY. */
	
    	/* --- CONFIGURATION DU CÔTÉ SUD-OUEST (116) --- */
    	/* On utilise une variable temporaire foo car la grille est fixe */
    	int foo          = put(gameObjet.grate, 116, 0);
    	prop[gameObjet.snake]  = put(gameObjet.snake, 116, 1);
    	prop[gameObjet.bird]   = put(gameObjet.bird, 116, 1);
    	prop[gameObjet.cage]   = put(gameObjet.cage, 116, 0);
    	prop[gameObjet.rod2]   = put(gameObjet.rod2, 116, 0);
    	prop[gameObjet.pillow] = put(gameObjet.pillow, 116, 0);
	
    	/* Le miroir est un cas spécial : il s'étend entre les deux pièces */
    	prop[gameObjet.mirror]  = put(gameObjet.mirror, 115, 0);
    	fixed[gameObjet.mirror] = 116;
	
    	/* --- NETTOYAGE DE L'INVENTAIRE --- */
    	/* On détruit tout ce que le joueur transporte pour éviter les triches */
    	/* (Comme garder les clés pour ouvrir la grille du dépôt) */
    	for (int i = 1; i <= 100; i++) {
L11010:     if (toting(i)) {
            	dstroy(i);
        	}
    	}
    	/* Message de transition : "A sepulchral voice intones..." ou le flash de lumière */
    	rspeak(132);
	
    	/* La grotte est officiellement scellée */
    	closed = true;
	
    	/* GOTO 2 : Retour au moteur principal pour décrire le nouveau lieu */
    	goto L2;


		/* ANOTHER WAY WE CAN FORCE AN END TO THINGS IS BY HAVING THE LAMP GIVE OUT. */
		/* WHEN IT GETS CLOSE, WE COME HERE TO WARN HIM. */

L12000:
    	/* --- REMPLACEMENT DES PILES --- */
    	rspeak(188);        /* "Your lamp is getting dim.. I'll replace the batteries." */
    	prop[gameObjet.batter] = 1;   /* Les piles passent à l'état "usagées" */
    	
    	/* Si le joueur portait les piles neuves, elles sont déposées au sol (vides) */
    	if (toting(gameObjet.batter)) {
        	drop(gameObjet.batter, loc);
    	}
    	
    	limit += 2500;      /* On ajoute 2500 tours de lumière ! */
    	lmwarn = false;     /* On réinitialise l'alerte de batterie faible */
    	goto L19999;

L12200:
    	/* --- AVERTISSEMENTS DE FIN DE BATTERIE --- */
    	/* Si on a déjà prévenu le joueur ou si la lampe n'est pas ici, on ne fait rien */
    	if (lmwarn || !here(gameObjet.lamp)) goto L19999;
	
    	lmwarn = true;
    	spk = 187;          /* "Your lamp is getting dim..." */
    	
    	/* Si les piles n'existent plus (détruites) */
    	if (place[gameObjet.batter] == 0) spk = 183; /* "...I'm afraid the batteries are dead." */
    	
    	/* Si les piles sont déjà usagées (prop 1) */
    	if (prop[gameObjet.batter] == 1)  spk = 189; /* "...and you're out of spare batteries." */
    	
    	rspeak(spk);
    	goto L19999;

L12400:
    	/* --- LA LAMPE S'ÉTEINT DÉFINITIVEMENT --- */
    	limit = -1;         /* La batterie est à plat */
    	prop[gameObjet.lamp] = 0;     /* La lampe passe à l'état "éteint" */
    	
    	/* Si le joueur a la lampe sur lui, il reçoit le message d'extinction */
    	if (here(gameObjet.lamp)) {
        	rspeak(184);    /* "Your lamp has run out of power." */
    	}
    	goto L19999;

L12600:
    	/* --- ÉCHEC À L'EXTÉRIEUR --- */
    	/* Si le joueur est dehors et n'a plus de lumière pour rentrer */
    	rspeak(185);        /* "There's not much point in wandering around out here..." */
    	gaveup = true;      /* Force l'abandon du joueur */
    	goto L20000;        /* Direction le calcul du score final */

		/* AND, OF COURSE, DEMO GAMES ARE ENDED BY THE WIZARD. */
		
		L13000:
    		/* Message système (MSPEAK) informant que le temps de démo est écoulé */
    		mspeak(1); 
    		
    		/* On marque la partie comme abandonnée pour le calcul du score */
    		gaveup = true;
    		
    		/* Direction la routine de score final */
    		goto L20000;
		
		/* OH DEAR, HE'S DISTURBED THE DWARVES. */

L19000:
    	/* Message 136 : "The dwarves are not as sleepy as they look..." 
       	ou une variante décrivant votre fin tragique. */
    	rspeak(136);
    	
		/* EXIT CODE. */
		
		/* THE PRESENT SCORING ALGORITHM IS AS FOLLOWS:                  */
		/* OBJECTIVE:          POINTS:         PRESENT TOTAL POSSIBLE: */
		/* GETTING WELL INTO CAVE    25                     25           */
		/* EACH TREASURE < CHEST     12                     60           */
		/* TREASURE CHEST ITSELF     14                     14           */
		/* EACH TREASURE > CHEST     16                    144           */
		/* SURVIVING              (MAX-NUM)*10              30           */
		/* NOT QUITTING               4                      4           */
		/* REACHING "CLOSNG"         25                     25           */
		/* "CLOSED": QUIT/KILLED     10                                  */
		/* KLUTZED         25                                  */
		/* WRONG WAY       30                                  */
		/* SUCCESS         45                     45           */
		/* CAME TO WITT'S END         1                      1           */
		/* ROUND OUT THE TOTAL        2                      2           */
		/* TOTAL:  350           */
		/* (POINTS CAN ALSO BE DEDUCTED FOR USING HINTS.)                */

L20000:
    	score = 0;
    	mxscor = 0;
	
    	/* FIRST TALLY UP THE TREASURES. MUST BE IN BUILDING AND NOT BROKEN. */
    	/* GIVE THE POOR GUY 2 POINTS JUST FOR FINDING EACH TREASURE.        */
	
    	for (i = 50; i <= maxtrs; i++) {
        	/* Label 20010 au sein de la boucle pour simuler le CONTINUE */
        	if (ptext[i] == 0) goto L20010;
	
        	/* Détermination de la valeur du trésor (K) */
        	k = 12;
        	if (i == gameObjet.chest) k = 14;
        	if (i > gameObjet.chest)  k = 16;
	
        	/* Si le trésor a été "trouvé" (prop >= 0), on donne 2 points */
        	if (prop[i] >= 0) score += 2;
	
        	/* Si le trésor est dans le bâtiment (place 3) et intact (prop 0) */
        	/* On ajoute le reste des points (K - 2) */
        	if (place[i] == 3 && prop[i] == 0) score += (k - 2);
	
        	/* Calcul du score maximum théorique */
        	mxscor += k;
	
L20010:
        	continue;
    	}
    	
/* NOW LOOK AT HOW HE FINISHED AND HOW FAR HE GOT. MAXDIE AND NUMDIE TELL US */
/* HOW WELL HE SURVIVED. GAVEUP SAYS WHETHER HE EXITED VIA QUIT. DFLAG WILL */
/* TELL US IF HE EVER GOT SUITABLY DEEP INTO THE CAVE. CLOSNG STILL INDICATES */
/* WHETHER HE REACHED THE ENDGAME. AND IF HE GOT AS FAR AS "CAVE CLOSED" */
/* (INDICATED BY "CLOSED"), THEN BONUS IS ZERO FOR MUNDANE EXITS OR 133, 134, */
/* 135 IF HE BLEW IT (SO TO SPEAK). */

    	/* Bonus de survie : 10 points par vie restante */
    	score += (maxdie - numdie) * 10;
    	mxscor += maxdie * 10;
	
    	/* Bonus de 4 points si on n'a pas abandonné (QUIT) ou si on n'est pas juste en train de consulter le score */
    	if (!(scorng || gaveup)) score += 4;
    	mxscor += 4;
	
    	/* Bonus de 25 points si on a atteint une profondeur suffisante (DFLAG) */
    	if (dflag != 0) score += 25;
    	mxscor += 25;
	
    	/* Bonus de 25 points si la phase de fermeture a commencé */
    	if (closng) score += 25;
    	mxscor += 25;
	
    	/* Si la grotte n'est pas encore fermée, on saute le bonus de fin de jeu */
    	if (!closed) goto L20020;
	
    	/* Bonus selon la manière dont on est sorti du dépôt final (le fameux BLAST) */
    	if (bonus == 0)   score += 10; /* Sortie normale */
    	if (bonus == 135) score += 25; /* "Klutzed" */
    	if (bonus == 134) score += 30; /* "Wrong way" */
    	if (bonus == 133) score += 45; /* "Success" (L'explosion parfaite) */

L20020:
    	mxscor += 45;
	
    	/* DID HE COME TO WITT'S END AS HE SHOULD? */
    	/* Le magazine déposé au lieu 108 (Witt's End) rapporte 1 point symbolique */
    	if (place[gameObjet.magzin] == 108) score += 1;
    	mxscor += 1;
	
    	/* ROUND IT OFF. Petit ajustement pour atteindre le total de 350 */
    	score += 2;
    	mxscor += 2;
	
    	/* DEDUCT POINTS FOR HINTS. HINTS < 4 ARE SPECIAL; SEE DATABASE DESCRIPTION. */
    	for (i = 1; i <= hntmax; i++) {
        	if (hinted[i]) {
            	score -= hints[i][2];
        	}
    	}
L20030: /* CONTINUE */
	
    	/* RETURN TO SCORE COMMAND IF THAT'S WHERE WE CAME FROM. */
    	if (scorng) goto L8241;
	
    	/* THAT SHOULD BE GOOD ENOUGH. LET'S TELL HIM ALL ABOUT IT. */
L20100:
		printf("\n\n\nYou scored %d out of a possible %d, using %d turns.\n", score, mxscor, turns);
	
    	/* --- ATTRIBUTION DU TITRE (CLASS) --- */
    	for (i = 1; i <= clsses; i++) {
        	if (cval[i] >= score) goto L20210;
    	}
	 	/* CONTINUE (Boucle finie sans trouver de rang) */
	
    	/* Si le score dépasse le maximum prévu dans la table */
    	printf("\nYOU JUST WENT OFF MY SCALE!!\n\n");
    	goto L25000;

L20210:
    /* Affiche le message de rang correspondant (ex: "Grandmaster") */
    speak(ctext[i]);

    /* Si c'est le rang maximum, message de félicitations */
    if (i == clsses - 1) goto L20220;

    /* Sinon, calcule combien de points manquent pour le rang suivant */
    k = cval[i] + 1 - score;
    
    /* CORRECTION : On utilise 'suffix' au lieu de 'kk' pour éviter 
       le conflit avec l'entier déclaré à la ligne 1161.
    */
    const char* suffix = (k == 1) ? ". " : "s.";

    printf("\nTO ACHIEVE THE NEXT HIGHER RATING, YOU NEED %d MORE POINT%s\n\n", k, suffix);
    goto L25000;

L20220:
    	printf("\nTO ACHIEVE THE NEXT HIGHER RATING WOULD BE A NEAT TRICK!\n");
    	printf("\nCONGRATULATIONS!!\n\n");

L25000:
		fclose(unit1);
    	exit(0); /* STOP */
END:
    return 0;
}

