#ifndef PARSER_H
#define PARSER_H

/*****************************************************************
 * parser.h : decoupe les messages IRC et les commandes tapees    *
 * (utilise par miniIRC.c)                                        *
 *                                                                *
 *   parse_msg     : une ligne recue du SERVEUR                   *
 *   parse_command : une ligne tapee par l'UTILISATEUR            *
 *   free_list     : libere la liste d'arguments rendue           *
 *                                                                *
 * Tous les arguments sont des COPIES (sur le tas) : on peut      *
 * liberer la ligne d'origine des que le parseur a rendu la main. *
 *****************************************************************/

enum msg_type {
  ERROR,        /* serveur : ERROR ;   les deux : plus de memoire (liste NULL) */
  UNKNOWN,      /* serveur : autre message ; commande : /inconnue */
  NO_CHANNEL,   /* commande : il faut un canal courant et on n'en a pas */
  INVALID,      /* commande : mauvais nombre d'arguments */
  EMPTY,        /* commande : ligne vide, rien a faire */
  PING,
  PRIVMSG,
  JOIN,
  PART,
  QUIT,
  NICK,
  USER
};

struct parser_output {
  enum msg_type type;
  char **arg_list;      /* liste terminee par NULL, ou NULL */
};

/*
 * Message du serveur, ex ":bob!b@hote PRIVMSG #chat :salut".
 * La ligne msg (sans "\r\n", sur le tas) appartient au parseur : il la libere.
 *
 *   ERROR    a[0] = texte
 *   PING     a[0] = jeton a renvoyer dans le PONG
 *   PRIVMSG  a[0] = emetteur  a[1] = destinataire  a[2] = texte
 *   JOIN     a[0] = qui       a[1] = canal
 *   PART     a[0] = qui       a[1] = canal  a[2] = raison (ou NULL)
 *   QUIT     a[0] = qui       a[1] = raison (ou NULL)
 *   NICK     a[0] = ancien    a[1] = nouveau
 *            liste NULL : pseudo refuse par le serveur (erreur 432/433/436)
 *   UNKNOWN  a[0] = ligne brute
 */
struct parser_output parse_msg(char *msg);

/*
 * Commande tapee par l'utilisateur. La ligne cmd n'est pas modifiee.
 *
 *   /join #canal                 JOIN     a[0] = canal
 *   /part [#canal] [raison...]   PART     a[0] = canal (courant par defaut)
 *                                         a[1] = raison (ou NULL)
 *   /nick pseudo                 NICK     a[0] = pseudo
 *   /user nom mode * nom reel... USER     a[0..2], a[3] = nom reel
 *   /msg cible texte...          PRIVMSG  a[0] = cible  a[1] = texte
 *   texte sans '/'               PRIVMSG  vers le canal courant
 *   /quit [raison...]            QUIT     a[0] = raison (ou NULL)
 */
struct parser_output parse_command(const char *cmd, const char *current_chanel);

/* Libere chaque chaine puis la liste. Accepte NULL. */
void free_list(char **list);

#endif /* !PARSER_H */
