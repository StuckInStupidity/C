#ifndef RESEAU_H
#define RESEAU_H

/*****************************************************************
 * reseau.h : en-tete commun aux complements                     *
 * (core, echo, wget, poll, miniIRC)                             *
*****************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#ifndef LONGUEUR_MAX
#define LONGUEUR_MAX 256
#endif

#define HTTP_PORT "80"      /* wget  : port du serveur web */
#define ECHO_PORT "8080"    /* echo  : port d'ecoute par defaut */
#define BACKLOG 10          /* echo  : taille de la file d'attente de listen */
#define BUFFER_SIZE 1024
#define OUTPUT_FILE "output"

/* ---------- core.c ---------- */
extern const char *net_error;   /* dernier message d'erreur de connect_socket */
int connect_socket(const char *host, const char *port, int family);
int create_srv_socket(const char *port);
int get_local_port(int fd);
int send_request(int fd, const char *buffer, size_t len);

#endif /* !RESEAU_H */
