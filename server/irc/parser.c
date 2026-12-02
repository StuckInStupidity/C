/*****************************************************************
 * parser.c : decoupe des messages IRC et des commandes           *
 * (voir parser.h pour ce que rend chaque type)                   *
 *                                                                *
 * Format d'un message IRC (RFC 1459 / 2812) :                    *
 *   [":" prefixe " "] commande { " " parametre } [" :" final]    *
 *   ex : ":bob!b@hote PRIVMSG #chat :salut tout le monde"        *
 *     prefixe = bob!b@hote  (on garde le pseudo : "bob")         *
 *     commande = PRIVMSG,  parametres = "#chat",                 *
 *     final = "salut tout le monde" (peut contenir des espaces)  *
 *****************************************************************/

#define _POSIX_C_SOURCE 200112L

#include <stdlib.h>
#include <string.h>
#include <strings.h>    /* strcasecmp */

#include "parser.h"

#define MAX_PARAMS 15   /* maximum autorisé par la RFC */

void free_list(char **list) {
  size_t i;
  if (list == NULL) return;
  for (i = 0; list[i] != NULL; i++) free(list[i]);
  free(list);
}

/*
 * Copie les n chaines de src dans une nouvelle liste terminee par NULL.
 * On s'arrete au premier NULL : les arguments optionnels sont a la fin.
 * Rend NULL seulement si la memoire manque.
 */
static char **make_list(const char **src, int n) {
  char **list = calloc((size_t) n + 1, sizeof(char *));
  int i;
  if (list == NULL) return NULL;
  for (i = 0; i < n && src[i] != NULL; i++) {
    size_t len = strlen(src[i]) + 1;
    if ((list[i] = malloc(len)) == NULL) {
      free_list(list);
      return NULL;
    }
    memcpy(list[i], src[i], len);
  }
  return list;
}

/* Remplit out avec une liste ; plus de memoire => type ERROR, liste NULL */
static struct parser_output sortie(enum msg_type type, const char **src, int n) {
  struct parser_output out;
  out.arg_list = make_list(src, n);
  out.type = out.arg_list != NULL ? type : ERROR;
  return out;
}

/*****************************************************************
 * Messages du serveur                                            *
 *****************************************************************/
struct parser_output parse_msg(char *msg) {
  struct parser_output out;
  const char *param[MAX_PARAMS];
  const char *a[3];
  const char *qui = "";          /* pseudo de l'emetteur ("" si pas de prefixe) */
  char *brut;                    /* copie intacte pour UNKNOWN */
  char *p = msg;
  char *commande;
  char *fin;
  size_t len = strlen(msg) + 1;
  int n = 0;

  /* On decoupe msg sur place : on garde d'abord une copie de la ligne */
  if ((brut = malloc(len)) == NULL) {
    free(msg);
    out.type = ERROR;
    out.arg_list = NULL;
    return out;
  }
  memcpy(brut, msg, len);

  /* Prefixe ":pseudo!user@hote" */
  if (*p == ':') {
    qui = ++p;
    if ((p = strchr(p, ' ')) == NULL) goto inconnu;
    *p++ = '\0';
    if ((fin = strchr(qui, '!')) != NULL) *fin = '\0';
  }

  /* Commande */
  while (*p == ' ') p++;
  commande = p;
  if ((p = strchr(p, ' ')) != NULL) *p++ = '\0';

  /* Parametres ; celui qui commence par ':' est le dernier et garde ses espaces */
  while (p != NULL && n < MAX_PARAMS) {
    while (*p == ' ') p++;
    if (*p == '\0') break;
    if (*p == ':') {
      param[n++] = p + 1;
      break;
    }
    param[n++] = p;
    if ((p = strchr(p, ' ')) != NULL) *p++ = '\0';
  }

  /* La copie brute ne sert que pour UNKNOWN */
  a[0] = qui;
  if (strcmp(commande, "ERROR") == 0) {
    a[0] = n >= 1 ? param[0] : "";
    out = sortie(ERROR, a, 1);
  } else if (strcmp(commande, "PING") == 0 && n >= 1) {
    a[0] = param[0];
    out = sortie(PING, a, 1);
  } else if (strcmp(commande, "PRIVMSG") == 0 && n >= 2) {
    a[1] = param[0]; a[2] = param[1];
    out = sortie(PRIVMSG, a, 3);
  } else if (strcmp(commande, "JOIN") == 0 && n >= 1) {
    a[1] = param[0];
    out = sortie(JOIN, a, 2);
  } else if (strcmp(commande, "PART") == 0 && n >= 1) {
    a[1] = param[0]; a[2] = n >= 2 ? param[1] : NULL;
    out = sortie(PART, a, 3);
  } else if (strcmp(commande, "QUIT") == 0) {
    a[1] = n >= 1 ? param[0] : NULL;
    out = sortie(QUIT, a, 2);
  } else if (strcmp(commande, "NICK") == 0 && n >= 1) {
    a[1] = param[0];
    out = sortie(NICK, a, 2);
  } else if (strcmp(commande, "432") == 0 || strcmp(commande, "433") == 0 || strcmp(commande, "436") == 0) {
    out.type = NICK;             /* pseudo invalide / deja pris / en collision */
    out.arg_list = NULL;
  } else goto inconnu;

  free(brut);
  free(msg);
  return out;

inconnu:
  /* On rend la copie brute telle quelle */
  out.type = UNKNOWN;
  out.arg_list = calloc(2, sizeof(char *));
  if (out.arg_list == NULL) {
    free(brut);
    out.type = ERROR;
  } else out.arg_list[0] = brut;
  free(msg);
  return out;
}

/*****************************************************************
 * Commandes de l'utilisateur                                     *
 *****************************************************************/

/* Rend le mot suivant (termine par '\0') et avance *p apres les espaces. */
static char *mot_suivant(char **p) {
  char *mot = *p;
  char *fin;
  if (*mot == '\0') return NULL;
  if ((fin = strchr(mot, ' ')) != NULL) {
    *fin++ = '\0';
    while (*fin == ' ') fin++;
    *p = fin;
  } else *p = mot + strlen(mot);
  return mot;
}

struct parser_output parse_command(const char *cmd, const char *current_chanel) {
  struct parser_output out = { UNKNOWN, NULL };
  const char *a[4];
  size_t len = strlen(cmd);
  char *ligne = malloc(len + 1);
  char *reste;
  char *verbe;

  if (ligne == NULL) {
    out.type = ERROR;
    return out;
  }
  memcpy(ligne, cmd, len + 1);

  /* On enleve les espaces (et un eventuel '\r') au debut et a la fin */
  while (len > 0 && (ligne[len - 1] == ' ' || ligne[len - 1] == '\r')) ligne[--len] = '\0';
  reste = ligne;
  while (*reste == ' ') reste++;

  if (*reste == '\0') {
    out.type = EMPTY;
  } else if (*reste != '/') {
    /* Texte simple : message pour le canal courant */
    if (current_chanel == NULL) {
      out.type = NO_CHANNEL;
    } else {
      a[0] = current_chanel; a[1] = reste;
      out = sortie(PRIVMSG, a, 2);
    }
  } else {
    reste++;
    verbe = mot_suivant(&reste);

    if (verbe == NULL) {
      out.type = UNKNOWN;
    } else if (strcasecmp(verbe, "join") == 0) {
      if ((a[0] = mot_suivant(&reste)) == NULL || *reste != '\0') out.type = INVALID;
      else out = sortie(JOIN, a, 1);
    } else if (strcasecmp(verbe, "part") == 0) {
      if ((a[0] = mot_suivant(&reste)) == NULL) a[0] = current_chanel;  /* /part tout court : canal courant */
      if (a[0] == NULL) {
        out.type = NO_CHANNEL;
      } else {
        a[1] = *reste != '\0' ? reste : NULL;
        out = sortie(PART, a, 2);
      }
    } else if (strcasecmp(verbe, "nick") == 0) {
      if ((a[0] = mot_suivant(&reste)) == NULL || *reste != '\0') out.type = INVALID;
      else out = sortie(NICK, a, 1);
    } else if (strcasecmp(verbe, "user") == 0) {
      a[0] = mot_suivant(&reste);
      a[1] = mot_suivant(&reste);
      a[2] = mot_suivant(&reste);
      if (*reste == ':') reste++;
      if (a[0] == NULL || a[1] == NULL || a[2] == NULL || *reste == '\0') {
        out.type = INVALID;
      } else {
        a[3] = reste;
        out = sortie(USER, a, 4);
      }
    } else if (strcasecmp(verbe, "msg") == 0) {
      if ((a[0] = mot_suivant(&reste)) == NULL || *reste == '\0') {
        out.type = INVALID;
      } else {
        a[1] = reste;
        out = sortie(PRIVMSG, a, 2);
      }
    } else if (strcasecmp(verbe, "quit") == 0) {
      a[0] = *reste != '\0' ? reste : NULL;
      out = sortie(QUIT, a, 1);
    } else {
      out.type = UNKNOWN;
    }
  }

  free(ligne);
  return out;
}
