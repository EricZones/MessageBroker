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
#define PUBLISHER_PREFIX "[Publisher2]"

int socket_fd = -1; // Socket file descriptor

// Signalhandler to free socket during termination
void catch (int signal)
{
    printf("%s Signal %d received. Shutting down...\n", PUBLISHER_PREFIX, signal);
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
    char buffer[512] = "";                  // Buffer for writing
    int buffer_len, bytes_total;            // Size of buffer und transferred bytes
    int counter = 0;                        // Sent messages counter

    // Check amount of args
    if (argc < 4)
    {
        fprintf(stderr, "%s Too few arguments. Syntax: <Broker address> <Topic> <Message>\n", PUBLISHER_PREFIX);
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

    // Check target topic for wildcard (Wildcard not allowed as publisher)
    if (strchr(argv[2], '#') != NULL)
    {
        fprintf(stderr, "%s Wildcard as Publisher not allowed\n", PUBLISHER_PREFIX);
        exit(1);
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
    printf("%s UDP socket created\n", PUBLISHER_PREFIX);

    // Broker-address configuration
    broker_addr_len = sizeof(broker_addr);
    memset(&broker_addr, 0, broker_addr_len);
    broker_addr.sin_family = AF_INET;
    broker_addr.sin_addr.s_addr = inet_addr(broker_ip_addr);
    broker_addr.sin_port = htons(BROKER_PORT);

    // Loop to extract topic and message from arguments
    for (int i = 2; i < argc; i++) {
        buffer_len = strlen(buffer);
        size_t arg_len = strlen(argv[i]);

        // Size including space + argument + \0
        size_t needed_len = (i > 2 ? 1 : 0) + arg_len + 1;

        // Check if next argument fits in buffer (Including bytes for counter)
        if (buffer_len + needed_len > sizeof(buffer) - 4) {
            fprintf(stderr, "%s Message is too long for buffer\n", PUBLISHER_PREFIX);
            break;
        }

        // Include space if current argument is not first argument
        if (i > 2) {
            strcat(buffer, " ");
        }

        // Append buffer with current word
        strcat(buffer, argv[i]);
    }

    // Calculating counter position in buffer
    char *counter_pos = buffer + strlen(buffer);

    // Infinite loop to send messages to broker
    while (1)
    {
        // Increment counter and replace it in message
        snprintf(counter_pos, sizeof(buffer) - strlen(buffer), " %d", ++counter);

        // Send message to broker
        buffer_len = strlen(buffer);
        bytes_total = sendto(socket_fd, buffer, buffer_len, 0, (struct sockaddr *) &broker_addr, broker_addr_len);
        if (bytes_total != buffer_len)
        {
            perror("sendto");
            continue;
        }
        printf("%s Published %d bytes to Broker %s with %s\n", PUBLISHER_PREFIX, bytes_total, inet_ntoa(broker_addr.sin_addr), buffer);
        sleep(10); // Message interval: 10 seconds
    }

}