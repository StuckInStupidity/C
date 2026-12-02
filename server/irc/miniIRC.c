/*****************************************************************
 * miniIRC.c : miniirc, un client IRC en ligne de commande        *
 *                                                                *
 *   get_socket   : connexion (connect_socket de core.c)          *
 *   read_msg     : un message du serveur (jusqu'a \r\n)          *
 *   read_command : une ligne tapee par l'utilisateur             *
 *   process_msg / process_command : reagir a l'un ou a l'autre   *
 *   run_client   : poll() surveille le clavier ET la socket      *
 *                                                                *
 *  - c'est le client TCP du livre (connexion, send, recv) mais   *
 *    pour un vrai protocole, dont les messages ont une fin       *
 *    ("\r\n") et non une taille fixe : read_msg lit octet par    *
 *    octet jusqu'a "\r\n" pour ne jamais avaler le message       *
 *    suivant (TCP est un flux, il n'y a pas de "frontieres de    *
 *    messages" comme en UDP) ;                                   *
 *    run_client utilise poll() (voir ../poll.c) pour surveiller  *
 *    le clavier et la socket en meme temps ;                     *
 *  - toute la logique (qui est dans quel canal, quel pseudo)     *
 *    est un petit automate pilote par ce que le SERVEUR confirme.*
 *                                                                *
 *****************************************************************/

#define _POSIX_C_SOURCE 200112L

#include <poll.h>
#include <signal.h>
#include <stdarg.h>

#include "../reseau.h"
#include "parser.h"

char *current_chanel = NULL;            /* canal courant (tas) */
char *username = NULL;                  /* pseudo (tas)        */
char *ancien_username = NULL;           /* pseudo d'avant un /nick pas encore confirme (tas), pour revenir en arriere si le serveur refuse */

/* Sortie propre : ferme la socket, libere les globales, quitte. */
static void quitter(int sock, int code) {
  if (sock >= 0) close(sock);
  free(current_chanel);
  free(username);
  free(ancien_username);
  current_chanel = NULL;
  username = NULL;
  ancien_username = NULL;
  exit(code);
}

static char *dup_str(const char *s) {
  size_t n = strlen(s) + 1;
  char *r = malloc(n);
  if (r != NULL) memcpy(r, s, n);
  return r;
}

/* Vrai si a et b sont non NULL et egales (un NULL ne matche jamais). */
static int meme(const char *a, const char *b) {
  return a != NULL && b != NULL && strcmp(a, b) == 0;
}

/* Comme dprintf : formate puis envoie, rend une valeur < 0 si echec. */
static int envoyer(int sock, const char *format, ...) {
  char tampon[1024];
  char *buf = tampon;
  va_list ap;
  int len;
  int ret;

  va_start(ap, format);
  len = vsnprintf(tampon, sizeof(tampon), format, ap);
  va_end(ap);
  if (len < 0) return -1;

  if ((size_t) len >= sizeof(tampon)) {
    buf = malloc((size_t) len + 1);
    if (buf == NULL) return -1;
    va_start(ap, format);
    vsnprintf(buf, (size_t) len + 1, format, ap);
    va_end(ap);
  }

  ret = send_request(sock, buf, (size_t) len);
  if (buf != tampon) free(buf);
  return ret;
}

static void erreur_ecriture(int sock, char **liste) {
  free_list(liste);
  fprintf(stderr, "miniirc: failed to write on socket\n");
  quitter(sock, 1);
}

static void erreur_memoire(int sock, char **liste) {
  free_list(liste);
  fprintf(stderr, "miniirc: out of memory\n");
  quitter(sock, 1);
}

static void affiche_erreur(const char *texte) {
  printf("[ERROR] %s\n", texte);
  fflush(stdout);
}

static int canal_valide(const char *c) {
  return c != NULL && c[0] == '#' && c[1] != '\0';
}

/*****************************************************************
 * Connexion                                                      *
 *****************************************************************/
int get_socket(const char *address, const char *port) {
  int fd = connect_socket(address, port, AF_UNSPEC);
  if (fd == -1) {
    fprintf(stderr, "miniirc: %s\n", net_error);
    exit(1);
  }
  return fd;
}

/*****************************************************************
 * Lecture                                                        *
 *****************************************************************/

/*
 * Lit la socket OCTET PAR OCTET jusqu'a "\r\n" : on ne lit jamais
 * un octet du message suivant, donc deux messages recus d'un coup
 * sortent bien l'un apres l'autre.
 * Rend la ligne sans "\r\n" (tas), ou NULL si la connexion se ferme
 * avant "\r\n" ou si 512 octets passent sans "\r\n".
 */
char *read_msg(int sock) {
  char buf[512];
  size_t n = 0;
  char c;
  ssize_t r;
  char *msg;

  while (n < sizeof(buf)) {
    r = read(sock, &c, 1);
    if (r < 0) {
      fprintf(stderr, "miniirc: could not read from socket\n");
      quitter(sock, 1);
    }
    if (r == 0) return NULL;  /* ferme avant \r\n */

    buf[n++] = c;
    if (n >= 2 && buf[n - 2] == '\r' && buf[n - 1] == '\n') {
      msg = malloc(n - 1);
      if (msg == NULL) {
        fprintf(stderr, "miniirc: malloc failed\n");
        quitter(sock, 1);
      }
      memcpy(msg, buf, n - 2);
      msg[n - 2] = '\0';
      return msg;
    }
  }
  return NULL;                          /* 512 octets sans \r\n */
}

/*
 * Lit une ligne sur l'entree standard (sans son '\n'), sur le tas.
 * Octet par octet aussi, a la place de getline : un buffer stdio
 * pourrait cacher des lignes a poll(), et le client semblerait bloque.
 */
char *read_command(void) {
  size_t cap = 64;
  size_t n = 0;
  char *line = malloc(cap);
  char *tmp;
  char c;
  ssize_t r;

  if (line == NULL) return NULL;

  while (1) {
    r = read(STDIN_FILENO, &c, 1);
    if (r <= 0) {
      if (n == 0) {
        free(line);
        return NULL;       /* fin de l'entree (^D) */
      }
      break;
    }
    if (c == '\n') break;
    if (n + 1 >= cap) {
      tmp = realloc(line, cap * 2);
      if (tmp == NULL) {
        free(line);
        return NULL;
      }
      line = tmp;
      cap *= 2;
    }
    line[n++] = c;
  }
  line[n] = '\0';
  return line;
}

void process_msg(char *msg, int sock) {
  struct parser_output out = parse_msg(msg);    /* msg appartient au parseur */
  char **a = out.arg_list;
  char *copie;

  switch (out.type) {
  case ERROR:
    if (a != NULL) fprintf(stderr, "miniirc: error: %s\n", a[0]);
    free_list(a);
    quitter(sock, 1);
    break;

  case PING:
    if (a != NULL && a[0] != NULL && envoyer(sock, "PONG :%s\r\n", a[0]) < 0) erreur_ecriture(sock, a);
    break;

  case PRIVMSG:
    if (a != NULL && (meme(a[1], current_chanel) || meme(a[1], username))) {
      printf("[%s] -> %s: %s\n", a[0], a[1], a[2]);
      fflush(stdout);
    }
    break;

  case JOIN:
    if (a == NULL) break;
    if (meme(a[0], username)) {         /* le serveur accepte NOTRE join */
      copie = dup_str(a[1]);
      if (copie == NULL) erreur_memoire(sock, a);
      free(current_chanel);
      current_chanel = copie;
    }
    if (meme(a[1], current_chanel)) {
      printf("[JOIN] %s joined %s\n", a[0], a[1]);
      fflush(stdout);
    }
    break;

  case PART:
    if (a == NULL) break;
    if (meme(a[1], current_chanel)) {
      if (a[2] != NULL) printf("[PART] %s left %s : %s\n", a[0], a[1], a[2]);
      else printf("[PART] %s left %s\n", a[0], a[1]);
      fflush(stdout);
    }
    if (meme(a[0], username)) {         /* le serveur accepte NOTRE part */
      free(current_chanel);
      current_chanel = NULL;
    }
    break;

  case QUIT:
    if (a == NULL) break;
    if (a[1] != NULL) printf("[QUIT] %s left the server : %s\n", a[0], a[1]);
    else printf("[QUIT] %s left the server\n", a[0]);
    fflush(stdout);
    break;

  case NICK:
    if (a == NULL) {                    /* pseudo refuse : on reprend l'ancien */
      free(username);
      username = ancien_username;
      ancien_username = NULL;
      printf("[ERROR] Nickname refused (invalid or already in use)\n");
      fflush(stdout);
    } else if (meme(a[1], username)) {  /* le serveur confirme NOTRE pseudo */
      free(ancien_username);
      ancien_username = NULL;
    }
    break;

  default:  /* UNKNOWN : a[0] = ligne brute */
    if (a != NULL && a[0] != NULL) {
      printf("%s\n", a[0]);
      fflush(stdout);
    }
    break;
  }

  free_list(a);
}

void process_command(char *cmd, int sock) {
  struct parser_output out = parse_command(cmd, current_chanel);
  char **a = out.arg_list;
  char *copie;
  int ret;

  free(cmd);

  switch (out.type) {
  case ERROR:
    envoyer(sock, "QUIT :client failure\r\n");
    free_list(a);
    fprintf(stderr, "miniirc: parsing failed (out of memory)\n");
    quitter(sock, 1);
    break;

  case UNKNOWN:
    affiche_erreur("Unknown command");
    break;

  case NO_CHANNEL:
    affiche_erreur("You must join a channel first");
    break;

  case INVALID:
    affiche_erreur("Invalid number of arguments");
    break;

  case JOIN:
    if (!canal_valide(a[0])) {
      affiche_erreur("Invalid channel name");
      break;
    }
    if (current_chanel != NULL && envoyer(sock, "PART %s\r\n", current_chanel) < 0) erreur_ecriture(sock, a);
    if (envoyer(sock, "JOIN %s\r\n", a[0]) < 0) erreur_ecriture(sock, a);
    break;

  case PART:
    if (!canal_valide(a[0])) {
      affiche_erreur("Invalid channel name");
      break;
    }
    if (!meme(a[0], current_chanel)) {
      affiche_erreur("You are not in this channel");
      break;
    }
    if (a[1] != NULL) ret = envoyer(sock, "PART %s :%s\r\n", a[0], a[1]);
    else ret = envoyer(sock, "PART %s\r\n", a[0]);
    if (ret < 0) erreur_ecriture(sock, a);
    break;

  case NICK:
    if (envoyer(sock, "NICK %s\r\n", a[0]) < 0) erreur_ecriture(sock, a);
    /* On prend le pseudo tout de suite (/user en a besoin avant que le
       serveur reponde), mais on garde l'ancien en cas de refus */
    copie = dup_str(a[0]);
    if (copie == NULL) erreur_memoire(sock, a);
    free(ancien_username);
    ancien_username = username;
    username = copie;
    break;

  case USER:
    if (!meme(a[0], username)) {
      affiche_erreur("Username does not match");
      break;
    }
    if (envoyer(sock, "USER %s %s %s :%s\r\n", a[0], a[1], a[2], a[3]) < 0) erreur_ecriture(sock, a);
    break;

  case PRIVMSG:
    if (a[0][0] == '#' && !meme(a[0], current_chanel)) {
      affiche_erreur("You are not in this channel");
      break;
    }
    if (envoyer(sock, "PRIVMSG %s :%s\r\n", a[0], a[1]) < 0) erreur_ecriture(sock, a);
    if (username != NULL) {                                                            /* le serveur ne nous renvoie pas */
      printf("[%s] -> %s: %s\n", username, a[0], a[1]);
      fflush(stdout);
    }
    break;

  case QUIT:
    if (a[0] != NULL) ret = envoyer(sock, "QUIT :%s\r\n", a[0]);
    else ret = envoyer(sock, "QUIT\r\n");
    if (ret < 0) erreur_ecriture(sock, a);
    free_list(a);
    quitter(sock, 0);
    break;

  default:
    break;
  }

  free_list(a);
}

/*****************************************************************
 * Boucle principale                                              *
 *   poll() attend le clavier OU la socket, sans bloquer sur      *
 *   l'un pendant que l'autre a quelque chose a dire.             *
 *   Ne revient jamais : on sort par /QUIT, ERROR, une panne...   *
 *****************************************************************/
void run_client(int sock) {
  struct pollfd fds[2];
  short pret = POLLIN | POLLHUP | POLLERR;
  char *msg;
  char *cmd;

  fds[0].fd = STDIN_FILENO;
  fds[0].events = POLLIN;
  fds[1].fd = sock;
  fds[1].events = POLLIN;

  while (1) {
    fds[0].revents = 0;
    fds[1].revents = 0;

    if (poll(fds, 2, -1) == -1) {
      fprintf(stderr, "miniirc: poll failed\n");
      quitter(sock, 1);
    }

    if (fds[1].revents & pret) {
      msg = read_msg(sock);
      if (msg == NULL) {
        fprintf(stderr, "miniirc: invalid message\n");
        quitter(sock, 1);
      }
      process_msg(msg, sock);
    }

    if (fds[0].revents & pret) {
      cmd = read_command();
      if (cmd == NULL) {                /* ^D : on part proprement */
        envoyer(sock, "QUIT\r\n");
        quitter(sock, 0);
      }
      process_command(cmd, sock);
    }
  }
}

int main(int argc, char **argv) {
  int sock;

  setvbuf(stdout, NULL, _IOLBF, 0);
  signal(SIGPIPE, SIG_IGN);     /* ecrire sur une socket fermee : -1, pas la mort */

  if (argc != 3) {
    fprintf(stderr, "Utilisation : %s <hote> <port>\n", argv[0]);
    return 1;
  }
  sock = get_socket(argv[1], argv[2]);
  run_client(sock);             /* ne revient jamais */
  return 0;
}
