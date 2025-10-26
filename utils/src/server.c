/********************************
 Name:     Alon Nov
 Exercise: TCP/UDP ping-pong
 Date:	   23.02.2025   
 Reviewer: Zack Molko

********************************/

#include <stdlib.h>			/* malloc, free */
#include <stdio.h>			/* puts */
#include <unistd.h>			/* close */
#include <string.h>			/* strcmp */
#include <assert.h>			/* assert */

#include "udp.h"			/* UDP API, Sock API */
#include "tcp_listener.h"	/* TCP API */
#include "server.h"			/* API */

#define STDIN (0)
#define FD_MAX (1024)

typedef int (*handler)(server_t*, int);

struct server
{
	fd_set fds;
	sockinfo* listener_socks[3];
	handler handlers[FD_MAX];
	int fdmax;
	int run_flag;
};

static void InitSet(server_t* server);
static void InsertFD(server_t* server, int newfd);
static void RemoveFD(server_t* server, int fd);
static int ClientHandler(server_t* server, int fd);
static int TCPHandler(server_t* server, int fd);
static int UDPHandler(server_t* server, int fd);
static int StdinHandler(server_t* server, int fd);


server_t* ServerCreate(const char* ipaddr, const char* port)
{
	sockinfo* udp = NULL;
	sockinfo* tcp = NULL;
	server_t* server = NULL;
	
	assert(ipaddr);
	assert(port);	
	
	server = (server_t*)calloc(1, sizeof(server_t));
	if(server == NULL)
	{
		puts("ServerCreate error");
		return NULL;
	}

	/* Create and bind sockets */
	udp = UDPCreate(ipaddr, port);
	tcp = TCPCreate(ipaddr, port);

	if( !tcp || !udp || SockBind(tcp) || SockBind(udp) || UDPSetBroadcast(udp))
	{
		puts("ServerCreate error");
		ServerDestroy(server);
		return NULL;
	}

	/* Initialize server struct */
	server->listener_socks[0] = tcp;
	server->listener_socks[1] = udp;	

	server->handlers[0] = StdinHandler;
	server->handlers[SockGetFD(tcp)] = TCPHandler;
	if(TCPlisten(SockGetFD(tcp)) != 0)
	{
		puts("ServerCreate error");
		ServerDestroy(server);
		return NULL;
	}

	server->handlers[SockGetFD(udp)] = UDPHandler;

	return server; 
}


void ServerDestroy(server_t* server)
{
	int i = 0;

	assert(server);

	if(server->listener_socks[0])
	{
		SockDestroy(server->listener_socks[0]);
	}
	if(server->listener_socks[1])
	{
		SockDestroy(server->listener_socks[1]);
	}

	for(i = 0; i < FD_MAX; ++i)
	{
		if(server->handlers[i] != NULL)
		{
			close(i);
		}
	}

	free(server);
	puts("server closed");
}


int ServerRun(server_t* server)
{
	int i = 0;
	int res = 0;
	struct timeval timeout = {0};

	assert(server);

	puts("server is running");

	server->run_flag = 1;

	while(server->run_flag == 1)
	{
		InitSet(server);

		timeout.tv_usec = 0;
		timeout.tv_sec = 7;
		res = select(server->fdmax + 1, &server->fds, NULL, NULL, &timeout);
		if(res == -1)
		{
			puts("ServerRun error");
			break;
		}
		
		for(i = 0; i < FD_MAX; ++i)
		{
			if(FD_ISSET(i, &server->fds))
			{
				server->handlers[i](server, i);
			}
		}

		if(res == 0)
		{
			puts("server still running...");
		}
	}
	
	ServerDestroy(server);

	return res;
}


static void InitSet(server_t* server)
{
	int i = 0;

	assert(server);

	server->fdmax = 0;
	FD_ZERO(&server->fds);

	for(i = 0; i < FD_MAX; ++i)
	{
		if(server->handlers[i] != NULL)
		{
			FD_SET(i, &server->fds);

			if(server->fdmax < i)
			{
				server->fdmax = i;
			}
		}
	}
}	


static int ClientHandler(server_t* server, int fd)
{
	char buffer[BUFSIZ] = {0};
	ssize_t res = TCPRecv(fd, buffer, BUFSIZ);

	assert(server);

	if(res == -1)
	{
		puts("ClientHandler error");
		return 1;
	}

	if(res == 0)
	{
		printf("socket %d disconnected\n", fd);
		RemoveFD(server, fd);
		return 1;
	}

	if(strcmp(buffer, "ping") == 0)
	{
		puts("recieved TCP ping");
		TCPSend(fd, "pong", 5);
	}

	return 0;
}


static void InsertFD(server_t* server, int newfd)
{
	assert(server);

	FD_SET(newfd, &(server->fds)); 	
	server->handlers[newfd] = ClientHandler;
}


static void RemoveFD(server_t* server, int fd)
{
	assert(server);

	FD_CLR(fd, &(server->fds)); 	
	server->handlers[fd] = NULL;
}


static int TCPHandler(server_t* server, int fd)
{
	int newfd = 0;

	assert(server);

	newfd = TCPAccept(fd);
	if(newfd == -1)
	{
		return 1;
	}

	InsertFD(server, newfd);  

	printf("new client: %d\n", newfd);

	return newfd;
}


static int UDPHandler(server_t* server, int fd)
{
	char buffer[BUFSIZ] = {0};
	ssize_t res;

	assert(server);

	struct sockaddr send_addr;
	ssize_t res = UDPRecvFrom(fd, &send_addr, buffer, BUFSIZ);
	if(res == -1)
	{
		puts("UDPHandler error");
		fflush(stdin);
		return res;
	}

	if(strcmp(buffer, "ping") == 0)
	{
		puts("recieved UDP ping");
		res = UDPSendTo(fd, &send_addr, "pong", 5);
		if(res == -1)
		{
			puts("UDPHandler error");
		}
	}
	
	return res;
}


static int StdinHandler(server_t* server, int fd)
{
	char buffer[BUFSIZ] = {0};
	(void)fd;

	assert(server);

	if(strcmp(fgets(buffer, 6, stdin), "ping\n") == 0)
	{
		puts("pong");
	}

	else if(strcmp(buffer, "quit\n") == 0)
	{
		puts("server stopped");
		server->run_flag = 0;
	}

	return 0;
}
