#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <signal.h>
#include <netdb.h>

// Broker port and prefix definition
#define BROKER_PORT 1883
#define SUBSCRIBER_PREFIX "[Subscriber]"

int socket_fd = -1; // Socket file descriptor

// Signalhandler to free socket during termination
void catch (int signal)
{
    printf("%s Signal %d received. Shutting down...\n", SUBSCRIBER_PREFIX, signal);
    if (socket_fd >= 0)
        close(socket_fd);
    exit(0);
}

int main(int argc, char **argv)
{
    // Definition of necessary variables
    char *broker_ip_addr;                   // IP-address of broker as input string
    struct sockaddr_in broker_addr;         // Address of broker
    socklen_t broker_addr_len;              // Address-length of broker
    char buffer[512];                       // Buffer for reading and writing
    int buffer_len, bytes_total;            // Size of buffer und transferred bytes

    // Check amount of args
    if (argc < 3)
    {
        fprintf(stderr, "%s Too few arguments. Syntax: <Broker address> <Topic>\n", SUBSCRIBER_PREFIX);
        exit(1);
    }

    // Query broker address in case of given hostname
    struct hostent *broker_hent;
    if((broker_hent = gethostbyname(argv[1])) != NULL)
    {
        broker_ip_addr = inet_ntoa(*(struct in_addr *) broker_hent->h_addr);
    } else
    {
        broker_ip_addr = argv[1];
    }

    // Catch and handle signals
    signal(SIGHUP, catch);
    signal(SIGINT, catch);
    signal(SIGQUIT, catch);
    signal(SIGTERM, catch);

    // Create and open UDP socket
    socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_fd < 0)
    {
        perror("socket");
        exit(1);
    }
    printf("%s UDP socket created\n", SUBSCRIBER_PREFIX);

    // Broker-address configuration
    broker_addr_len = sizeof(broker_addr);
    memset(&broker_addr, 0, broker_addr_len);
    broker_addr.sin_family = AF_INET;
    broker_addr.sin_addr.s_addr = inet_addr(broker_ip_addr);
    broker_addr.sin_port = htons(BROKER_PORT);

    // Set UDP connection target in socket
    if (connect(socket_fd, (struct sockaddr *) &broker_addr, broker_addr_len) < 0) {
        perror("connect");
        close(socket_fd);
        exit(1);
    }

    // Extract topic from arguments and prevent buffer-overflow
    snprintf(buffer, sizeof(buffer), "%s", argv[2]);

    // Subscribe to topic at broker
    buffer_len = strlen(buffer);
    bytes_total = send(socket_fd, buffer, buffer_len, 0);
    if (bytes_total != buffer_len)
    {
        perror("sendto");
        close(socket_fd);
        exit(1);
    }
    printf("%s Subscribed with %d bytes to Broker %s and topic %s\n", SUBSCRIBER_PREFIX, bytes_total, inet_ntoa(broker_addr.sin_addr), buffer);

    // Infinite waiting-loop for incoming messages from broker
    while (1)
    {
        // Receive incoming message and print to console
        bytes_total = recv(socket_fd, buffer, sizeof(buffer)-1, 0);
        if (bytes_total <= 0)
        {
            perror("recvfrom");
            continue;
        }
        buffer[bytes_total] = '\0';
        printf("%s Received %d bytes from Broker %s: %s\n", SUBSCRIBER_PREFIX, bytes_total, inet_ntoa(broker_addr.sin_addr), buffer);
    }

}