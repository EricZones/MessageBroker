#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <arpa/inet.h>
#include <signal.h>
#include <stdbool.h>

// Broker- and status-port definition and message prefix
#define BROKER_PORT 1883
#define BROKER_STATUS_PORT 4848
#define BROKER_PREFIX "[Broker]"

// Maximum topic length
#define MAX_TOPIC_LEN 128

int broker_socket_fd = -1; // Socket file descriptor of broker
int broker_status_fd = -1; // Socket file descriptor of broker for status requests

// Structure for subscriber
typedef struct ClientNode {
    struct sockaddr_in addr;
    struct ClientNode *next;
} ClientNode;

// Structure for topics
typedef struct TopicNode {
    char topic[MAX_TOPIC_LEN];
    ClientNode *subscribers;
    struct TopicNode *next;
} TopicNode;

// Linked list for topics
TopicNode *topics = NULL;

// Compare current topic with subscriber topic
bool topic_matches(const char *subscribed, const char *published) {
    // Check if subscribed topic is wildcard (#)
    if (strcmp(subscribed, "#") == 0) return true;

    const char *s = subscribed;
    const char *p = published;

    // Loop over topic length
    while (*s && *p) {
        // In case of wildcard double-check if wildcard at end of string
        if (*s == '#') {
            return *(s + 1) == '\0';
        }

        // Loop break if different chars in both topic strings
        if (*s != *p) break;

        s++;
        p++;
    }

    // Check if both topics are identical
    if (strncmp(subscribed, published, strlen(subscribed)) == 0)
        return true;

    // Implementation of special case: "Room/#" should match "Room/temperature"
    size_t len = strlen(subscribed);
    if (len >= 2 && strcmp(subscribed + len - 2, "/#") == 0) {
        return strncmp(subscribed, published, len - 2) == 0 &&
               (published[len - 2] == '/' || published[len - 2] == '\0');
    }

    return strcmp(subscribed, published) == 0;
}

// Adding a subscriber to active subscribers
void add_subscriber(const char *topic, struct sockaddr_in *subscriber_addr) {
    TopicNode *current = topics;

    // Check if subscribed topic already existing
    while (current != NULL) {
        if (strcmp(current->topic, topic) == 0) break;
        current = current->next;
    }

    // Creating new topic for subscribed topic
    if (current == NULL) {
        current = malloc(sizeof(TopicNode));
        strncpy(current->topic, topic, MAX_TOPIC_LEN);
        current->subscribers = NULL;
        current->next = topics;
        topics = current;
    }

    // Check if subscriber already subscribed to target topic
    ClientNode *subscribers = current->subscribers;
    while (subscribers != NULL) {
        if (memcmp(&subscribers->addr, subscriber_addr, sizeof(struct sockaddr_in)) == 0) {
            return; // Already subscriber of target topic
        }
        subscribers = subscribers->next;
    }

    // Adding subscriber to topic
    ClientNode *subscriber = malloc(sizeof(ClientNode));
    subscriber->addr = *subscriber_addr;
    subscriber->next = current->subscribers;
    current->subscribers = subscriber;
}

// Forward message of topic to subscribers
int publish_message(const char *topic, char *separator) {
    TopicNode *current = topics;
    int clients = 0; // Subscriber amount counter of topic (Wildcard inclusive)

    // Loop to forward message to all subscribers
    while (current != NULL) {
        // Loop over subscriber of current topic
        if (topic_matches(current->topic, topic)) {
            ClientNode *subscribers = current->subscribers;
            while (subscribers != NULL) {
                clients++;
                *separator = ' '; // Replacing null-terminator to forward topic + message
                sendto(broker_socket_fd, topic, strlen(topic), 0,
                       (struct sockaddr *) &subscribers->addr, sizeof(subscribers->addr));
                *separator = '\0'; // Repasting null-terminator to let topic be interpreted as string
                subscribers = subscribers->next;
            }
        }
        current = current->next;
    }
    return clients;
}

// Signalhandler to free sockets during termination
void catch (int signal)
{
    printf("%s Signal %d received. Shutting down...\n", BROKER_PREFIX, signal);
    if (broker_socket_fd >= 0)
        close(broker_socket_fd);
    if (broker_status_fd >= 0)
        close(broker_status_fd);
    exit(0);
}

int main(int argc, char **argv)
{
    // Definition of necessary variables
    struct sockaddr_in broker_addr, client_addr;    // Addresses of broker and client
    socklen_t broker_addr_len, client_addr_len;     // Address-lengths of broker and client
    fd_set read_fds;                                // File descriptor set for reading
    char buffer[512];                               // Buffer for reading and writing
    int buffer_len, bytes_total;                    // Size of buffer and transferred bytes
    int result;                                     // Return value of functions

    struct sockaddr_in broker_status_addr;          // Broker address for status requests
    socklen_t broker_status_addr_len;               // Address-length of broker for status requests

    // Catch and handle signals
    signal(SIGHUP, catch);
    signal(SIGINT, catch);
    signal(SIGQUIT, catch);
    signal(SIGTERM, catch);

    // Create and open UDP broker socket
    broker_socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (broker_socket_fd < 0)
    {
        perror("socket");
        exit(1);
    }
    printf("%s UDP socket created\n", BROKER_PREFIX);

    // Create and open UDP broker-status socket
    broker_status_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (broker_status_fd < 0)
    {
        perror("socket");
        exit(1);
    }
    printf("%s UDP status socket created\n", BROKER_PREFIX);

    // Broker-address configuration
    broker_addr_len = sizeof(broker_addr);
    memset(&broker_addr, 0, broker_addr_len);
    broker_addr.sin_family = AF_INET;
    broker_addr.sin_addr.s_addr = INADDR_ANY;
    broker_addr.sin_port = htons(BROKER_PORT);

    // Broker-status-address configuration
    broker_status_addr_len = sizeof(broker_status_addr);
    memset(&broker_status_addr, 0, broker_status_addr_len);
    broker_status_addr.sin_family = AF_INET;
    broker_status_addr.sin_addr.s_addr = INADDR_ANY;
    broker_status_addr.sin_port = htons(BROKER_STATUS_PORT);

    // Binding socket to broker-address
    result = bind(broker_socket_fd, (struct sockaddr *) &broker_addr, broker_addr_len);
    if (result < 0)
    {
        perror("bind");
        close(broker_socket_fd);
        close(broker_status_fd);
        exit(1);
    }
    printf("%s UDP socket bound to port %d\n", BROKER_PREFIX, ntohs(broker_addr.sin_port));

    // Binding status-socket to broker-status-address
    result = bind(broker_status_fd, (struct sockaddr *) &broker_status_addr, broker_status_addr_len);
    if (result < 0)
    {
        perror("bind");
        close(broker_socket_fd);
        close(broker_status_fd);
        exit(1);
    }
    printf("%s UDP status socket bound to port %d\n", BROKER_PREFIX, ntohs(broker_status_addr.sin_port));

    // Waiting for incoming messages at UDP socket with infinite loop
    while (1)
    {

        // Implementing synchrone I/O multiplexing with file descriptors for sockets
        FD_ZERO(&read_fds);
        FD_SET(broker_socket_fd, &read_fds);
        FD_SET(broker_status_fd, &read_fds);
        result = select(broker_status_fd+1, &read_fds, NULL, NULL, NULL);
        if (result < 0)
        {
            perror("select");
            continue;
        }

        // React on incoming messages of publisher and subscriber at broker socket
        if (FD_ISSET(broker_socket_fd, &read_fds))
        {
            // Receiving message of publisher or subscriber
            client_addr_len = sizeof(client_addr);
            bytes_total = recvfrom(broker_socket_fd, buffer, sizeof(buffer)-1, 0, (struct sockaddr *) &client_addr, &client_addr_len);
            if (bytes_total <= 0)
            {
                perror("recvfrom");
                continue;
            }
            buffer[bytes_total] = '\0';
            printf("%s Received %d bytes from Client %s (%s)\n", BROKER_PREFIX, bytes_total, inet_ntoa(client_addr.sin_addr), buffer);

            // Check received message on space after first argument (Interpretation of publisher or subscriber)
            char *space = strchr(buffer, ' ');
            if (space == NULL) // No space in message: Subscriber subscribes to a topic
            {
                add_subscriber(buffer, &client_addr);
                printf("%s Subscriber %s subscribed to topic %s\n", BROKER_PREFIX, inet_ntoa(client_addr.sin_addr), buffer);
            } else // More than one argument: Message of publisher
            {
                *space = '\0'; // Split string after first space (Excluding the topic)
                const char *topic = buffer;
                const char *message = space + 1;
                const int clients = publish_message(topic, space);
                printf("%s Publisher %s published message \"%s\" to topic %s for %d Subscriber\n", BROKER_PREFIX, inet_ntoa(client_addr.sin_addr), message, topic, clients);
            }
        }

        // React on incoming messages at broker-status socket
        if (FD_ISSET(broker_status_fd, &read_fds))
        {
            // Receiving message of status-client
            client_addr_len = sizeof(client_addr);
            bytes_total = recvfrom(broker_status_fd, buffer, sizeof(buffer)-1, 0, (struct sockaddr *) &client_addr, &client_addr_len);
            if (bytes_total <= 0)
            {
                perror("recvfrom");
                continue;
            }
            buffer[bytes_total] = '\0';
            printf("%s Received %d bytes from Status-Client %s (%s)\n", BROKER_PREFIX, bytes_total, inet_ntoa(client_addr.sin_addr), buffer);

            // Amount of active topics counter (Simple demonstration, easily expandable to match any needs)
            int topic_count = 0;
            TopicNode *current = topics;
            while (current != NULL)
            {
                topic_count++;
                current = current->next;
            }

            // Write message with counter in buffer
            snprintf(buffer, sizeof(buffer), "Active topics: %d", topic_count);

            // Send message to status-client
            buffer_len = strlen(buffer);
            bytes_total = sendto(broker_status_fd, buffer, buffer_len, 0, (struct sockaddr *) &client_addr, client_addr_len);
            if (bytes_total != buffer_len)
            {
                perror("sendto");
                continue;
            }
            printf("%s Sent %d bytes to Status-Client %s with status: %s\n", BROKER_PREFIX, bytes_total, inet_ntoa(client_addr.sin_addr), buffer);
        }
    }
}
