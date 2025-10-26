/********************************
 Name:     Alon Nov
 Exercise: TCP/UDP ping-pong
 Date:	   23.02.2025   
 Reviewer: Zack Molko

********************************/

#ifndef _SERVER_H_ 
#define _SERVER_H_

#include "sockets.h"

typedef struct server server_t;

server_t* ServerCreate(const char* ipaddr, const char* port);

void ServerDestroy(server_t* serv);

int ServerRun(server_t* serv);


#endif /* SERVER */