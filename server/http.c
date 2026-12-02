/*****************************************************************
 * http.c : un tout petit wget (HTTP seulement)                   *
 * Utilisation :  ./wget http://example.com/index.html            *
 *                ./wget example.com /index.html                  *
 *                ./wget http://127.0.0.1:8000/fichier            *
 * Le corps de la reponse est ecrit dans ./output                 *
 *****************************************************************/

#define _POSIX_C_SOURCE 200112L
#include "reseau.h"

/*
 * Lit la socket jusqu'a la fermeture par le serveur (read rend 0).
 * Le buffer grandit au fur et a mesure (taille doublee a chaque fois).
 * Retourne le buffer alloue et met sa taille dans *len, ou NULL.
 */
char *receive_response(int fd, size_t *len) {
  size_t capacity = BUFFER_SIZE;
  size_t total = 0;
  size_t new_cap;
  char *resp = malloc(capacity);
  char *tmp;
  ssize_t n;

  if (resp == NULL) return NULL;

  while (1) {
    if (total == capacity) {
      new_cap = capacity * 2;
      tmp = realloc(resp, new_cap);
      if (tmp == NULL) {
        free(resp);
        return NULL;
      }
      resp = tmp;
      capacity = new_cap;
    }

    n = read(fd, resp + total, capacity - total);
    if (n == -1) {
      free(resp);
      return NULL;
    }
    if (n == 0) break;   /* serveur ferme : reponse complete */
    total += (size_t) n;
  }

  *len = total;
  return resp;
}

/*
 * Lit le code de statut sur la 1re ligne de la reponse :
 *   "HTTP/1.0 200 OK\r\n..."  ->  200
 * Retourne le code, ou -1 si la ligne n'a pas la bonne forme.
 */
int get_status(const char *resp, size_t len) {
  char ligne[64];
  size_t i;
  int code;

  /* On copie la 1re ligne dans une vraie chaine C pour pouvoir utiliser sscanf */
  for (i = 0; i < len && i < sizeof(ligne) - 1 && resp[i] != '\r'; i++) ligne[i] = resp[i];
  ligne[i] = '\0';

  if (sscanf(ligne, "HTTP/%*s %d", &code) != 1) return -1;
  return code;
}

/*
 * Une reponse HTTP = ligne de statut + en-tetes + ligne vide + corps.
 * La ligne vide, c'est "\r\n\r\n" : on ecrit dans OUTPUT_FILE
 * uniquement ce qui vient apres.
 * La reponse n'est pas une chaine C (pas de '\0') : pas de strstr,
 * on cherche le separateur avec memcmp.
 * Met la taille du corps dans *body_len.
 * Retourne 0, ou -1 (pas de separateur, erreur d'ecriture).
 */
int save_body(const char *resp, size_t len, size_t *body_len_out) {
  static const char sep[] = "\r\n\r\n";
  size_t sep_len = 4;
  size_t body_start = 0;
  size_t body_len;
  size_t i;
  int found = 0;
  FILE *f;

  if (resp == NULL || len < sep_len) return -1;

  for (i = 0; i + sep_len <= len; i++) {
    if (memcmp(resp + i, sep, sep_len) == 0) {
      body_start = i + sep_len;
      found = 1;
      break;
    }
  }
  if (!found) return -1;

  f = fopen(OUTPUT_FILE, "wb");         /* "b" : octet par octet (images...) */
  if (f == NULL) return -1;

  body_len = len - body_start;
  if (body_len > 0 && fwrite(resp + body_start, 1, body_len, f) != body_len) {
    fclose(f);
    return -1;
  }
  if (fclose(f) != 0) return -1;
  *body_len_out = body_len;
  return 0;
}

/* Telecharge http://host:port/chemin dans OUTPUT_FILE. */
static int wget(const char *host, const char *port, const char *chemin) {
  char requete[BUFFER_SIZE];
  char *resp;
  size_t len = 0;
  size_t body_len = 0;
  int fd;
  int n;
  int code;

  if (strcmp(port, HTTP_PORT) == 0)
    n = snprintf(requete, sizeof(requete),
                 "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",
                 chemin, host);
  else
    n = snprintf(requete, sizeof(requete),
                 "GET %s HTTP/1.0\r\nHost: %s:%s\r\nConnection: close\r\n\r\n",
                 chemin, host, port);
  if (n < 0 || (size_t) n >= sizeof(requete)) {
    fprintf(stderr, "wget: adresse trop longue\n");
    return 1;
  }

  if ((fd = connect_socket(host, port, AF_UNSPEC)) == -1) {
    fprintf(stderr, "wget: %s\n", net_error);
    return 1;
  }
  fprintf(stdout, "wget: connecte a %s\n", host);

  if (send_request(fd, requete, (size_t) n) == -1) {
    perror("wget: probleme a l'envoi");
    close(fd);
    return 1;
  }

  resp = receive_response(fd, &len);
  close(fd);
  if (resp == NULL) {
    fprintf(stderr, "wget: probleme a la reception\n");
    return 1;
  }

  /* 200 = OK. Le reste (404 introuvable, 301 redirection...) : on
     n'enregistre rien, sinon on sauverait la page d'erreur du serveur. */
  code = get_status(resp, len);
  if (code != 200) {
    if (code == -1) fprintf(stderr, "wget: reponse HTTP invalide (%lu octets)\n", (unsigned long) len);
    else fprintf(stderr, "wget: le serveur a repondu %d, rien n'est enregistre\n", code);
    free(resp);
    return 1;
  }

  if (save_body(resp, len, &body_len) == -1) {
    fprintf(stderr, "wget: reponse HTTP invalide (%lu octets)\n", (unsigned long) len);
    free(resp);
    return 1;
  }
  fprintf(stdout, "wget: %lu octets recus, corps de %lu octets enregistre dans '%s'\n", (unsigned long) len, (unsigned long) body_len, OUTPUT_FILE);
  free(resp);
  return 0;
}

int main(int argc, char **argv) {
  char host[LONGUEUR_MAX];
  const char *port = HTTP_PORT;
  const char *url;
  const char *chemin = "/";
  const char *slash;
  char *deux_points;
  size_t len;

  if (argc < 2 || argc > 3) {
    fprintf(stderr, "Utilisation : %s <url> | %s <hote> [chemin]\n", argv[0], argv[0]);
    return 1;
  }

  url = argv[1];
  if (strncmp(url, "http://", 7) == 0) url += 7;

  slash = strchr(url, '/');
  if (slash != NULL) {
    len = (size_t) (slash - url);
    chemin = slash;
    if (argc == 3) fprintf(stderr, "wget: le chemin est deja dans l'url, '%s' est ignore\n", argv[2]);
  } else {
    len = strlen(url);
    if (argc == 3) chemin = argv[2];
  }

  if (len == 0 || len >= sizeof(host)) {
    fprintf(stderr, "wget: nom d'hote invalide\n");
    return 1;
  }
  memcpy(host, url, len);
  host[len] = '\0';

  /* hote:port (un seul ':' : pas d'adresse IPv6 ici) */
  deux_points = strchr(host, ':');
  if (deux_points != NULL && strchr(deux_points + 1, ':') == NULL) {
    *deux_points = '\0';
    port = deux_points + 1;
    if (host[0] == '\0' || port[0] == '\0') {
      fprintf(stderr, "wget: nom d'hote invalide\n");
      return 1;
    }
  }

  return wget(host, port, chemin);
}
