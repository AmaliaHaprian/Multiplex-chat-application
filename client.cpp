#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

fd_set read_fds, master; // temp file descriptor list for select()
int sock, udp_sock;        //socket
struct sockaddr_in servaddr;
struct sockaddr_in udp_addr;
char buf[256], tmpbuf[256];  // buffer for client data
int nbytes, ret, int_port;

int client_count = 0;
int i, crt, newfd, fdmax, my_udp_port;

struct Peer {
    struct sockaddr_in addr;
    int udp_port;
};

struct Peer peers[10];

struct sockaddr_in getSocketName(int s, bool local_or_remote) {
    struct sockaddr_in addr;
    int addrlen = sizeof(addr);
    int ret;

    memset(&addr, 0, sizeof(addr));
    ret = (local_or_remote == true ? getsockname(s, (struct sockaddr*)&addr, (socklen_t*)&addrlen) :
        getpeername(s, (struct sockaddr*)&addr, (socklen_t*)&addrlen));
    if (ret < 0)
        perror("getsock(peer)name");
    return addr;
}

char* getIPAddress(int s, bool local_or_remote) {
    struct sockaddr_in addr;
    addr = getSocketName(s, local_or_remote);
    return inet_ntoa(addr.sin_addr);
}

int main(int argc, char** argv)
{
    if (argc < 4) {
        printf("Usage:\n%s <hostname or IP address> <portno> <udp_port>\n", argv[0]);
        exit(1);
    }

    int_port = atoi(argv[2]);
    my_udp_port = atoi(argv[3]);

    int ipaddr = inet_addr(argv[1]);
    // check if address is a hostname

    printf("%s => %d ip address\n", argv[1], ipaddr);
    if (ipaddr == -1) {
        struct in_addr inaddr;
        struct hostent* host = gethostbyname(argv[1]);
        if (host == NULL) {
            printf("Error getting the host address\n");
            exit(1);
        }
        memcpy(&inaddr.s_addr, host->h_addr_list[0], sizeof(inaddr));
        printf("Connecting to %s ...\n", inet_ntoa(inaddr));
        memcpy(&ipaddr, host->h_addr_list[0], sizeof(unsigned long int));
    }

    // get the socket
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        exit(1);
    }

    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = ipaddr;
    servaddr.sin_port = htons(int_port);

    // connect to server
    if (connect(sock, (struct sockaddr*)&servaddr, sizeof(servaddr)) < 0) {
        perror("connect");
        exit(1);
    }
    printf("Connected!\n");

    udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&udp_addr, 0, sizeof(udp_addr));
    udp_addr.sin_family = AF_INET;
    udp_addr.sin_addr.s_addr = INADDR_ANY;
    udp_addr.sin_port = htons(my_udp_port);

    if (bind(udp_sock, (struct sockaddr*)&udp_addr, sizeof(udp_addr)) < 0) {
        perror("UDP bind");
        exit(EXIT_FAILURE);
    }

    // add the listener to the master set
    FD_ZERO(&read_fds);    // clear the set
    FD_ZERO(&master);
    FD_SET(0, &master);
    FD_SET(sock, &master);
    FD_SET(udp_sock, &master);
    fdmax = sock;
    if (udp_sock > fdmax) fdmax = udp_sock;

    nbytes = recv(sock, buf, sizeof(buf), 0);
    write(1, buf, nbytes);
    printf("Received welcome message\n");

    // send my port
    my_udp_port = htons(my_udp_port);
    nbytes = send(sock, (char*)&my_udp_port, sizeof(int), 0);
    if (nbytes < 0) {
        perror("Error send");
        exit(-1);
    }
    printf("Sent my port.\n");
    my_udp_port = ntohs(my_udp_port);

    // upon connection read the number of clients connected and add them to the master set
    nbytes = recv(sock, (char*)&client_count, sizeof(int), 0);
    if (nbytes < 0) {
        perror("Error recv");
        exit(-1);
    }

    client_count = ntohs(client_count);

    printf("Client number: %d\n", client_count);
    for (i = 0;i < client_count;i++) {
        recv(sock, (char*)&peers[i].addr, sizeof(struct sockaddr_in), 0);
        recv(sock, (char*)&peers[i].udp_port, sizeof(int), 0);
        peers[i].udp_port = ntohs(peers[i].udp_port);
    }
    printf("Done.\n");

    for (;;) {
        read_fds = master;
        if (select(fdmax + 1, &read_fds, NULL, NULL, NULL) == -1) {
            perror("select");
            exit(1);
        }

        for (i = 0; i <= fdmax; i++) {
            crt = i;
            if (FD_ISSET(i, &read_fds)) {
                // check if read from keyboard 
                if (FD_ISSET(0, &read_fds)) {
                    memset(buf, 0, sizeof(buf));
                    nbytes = read(0, buf, sizeof(buf) - 1);
                    if (strncmp(buf, "exit", 4) == 0) {
                        send(sock, buf, strlen(buf), 0);

                        //exit(0);
                    }

                    for (int i = 0;i < client_count;i++) {
                        struct sockaddr_in peer = peers[i].addr;
                        peer.sin_port = htons(peers[i].udp_port);
                        ret = sendto(udp_sock, buf, strlen(buf), 0, (struct sockaddr*)&peer, sizeof(peer));
                        if (ret <= 0) {
                            perror("send");
                            exit(1);
                        }
                        printf("Sent message to: %s %d\n", inet_ntoa(peer.sin_addr), ntohs(peer.sin_port));
                    }
                    //else  printf("WARNING Not all data has been sent: %d bytes out of %d\n", ret, nbytes);
                }

                // check if read from server
                if (FD_ISSET(sock, &read_fds)) {
                    nbytes = read(sock, buf, sizeof(buf) - 1);
                    if (nbytes <= 0) {
                        printf("Server has closed connection... closing...\n");
                        exit(2);
                    }

                    if (strncmp(buf, "Request", 7) == 0) {
                        write(1, buf, nbytes);
                        exit(0);
                    }
                    else if (strncmp(buf, "Client connected", 16) == 0) {
                        struct Peer peer;
                        recv(sock, (char*)&peer.addr, sizeof(peer.addr), 0);
                        recv(sock, (char*)&peer.udp_port, sizeof(int), 0);
                        peer.udp_port = ntohs(peer.udp_port);
                        peers[client_count] = peer;
                        client_count++;
                        printf("New client: %s %d\n", inet_ntoa(peer.addr.sin_addr), peer.udp_port);
                    }
                    else if (strncmp(buf, "Client disconnected", 19) == 0) write(1, buf, nbytes);
                }

                // check if we received something from another client
                else if (FD_ISSET(udp_sock, &read_fds)) {
                    struct sockaddr_in peer;
                    int length = sizeof(struct sockaddr_in);
                    memset(buf, 0, sizeof(buf));
                    nbytes = recvfrom(udp_sock, buf, sizeof(buf), 0, (struct sockaddr*)&peer, (socklen_t*)&length);
                    printf("Received: %s\n", buf);
                }
                // else {
                //     //read from the clients
                //     nbytes=recv(i, buf, sizeof(buf), 0);
                //     buf[nbytes]=0;
                //     sprintf(tmpbuf, "<%s - [%d]> %s",getIPAddress(crt, false),crt, buf);
                //     printf("%s", tmpbuf);
                // }
            }
        }
    }
    return 0;
}
