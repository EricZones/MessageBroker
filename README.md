# MessageBroker

This project implements a distributed Publish-Subscribe architecture with broker, subscriber and publisher using UDP. Additionally, status requests with a dedicated socket can be performed.

## Features
- **Broker:**
    - Offers socket for publisher/subscriber communication (1883 by default)
    - Offers dedicated socket for status-request communication (4848 by default)
    - Linked list for active topics and subscribers
    - Console outputs for debugging and logging
- **Subscriber:**
    - Dynamic configuration with arguments (broker address, topic)
    - Hostname and ip-address allowed
    - Infinite loop to wait for incoming messages on subscribed topic
    - Console outputs for debugging, logging and incoming messages
- **Publisher:**
    - Dynamic configuration with arguments (broker address, topic, message)
    - Hostname and ip-address allowed
    - Transfers specified message to broker one time and terminates
- **Publisher2:**
    - ... see Publisher
    - Transfers message unlimited times in specified interval (10 seconds by default)
- **Status:**
    - Dynamic configuration with arguments (broker address)
    - Hostname and ip-address allowed
    - Sends default status-request (Amount of active topics) to broker and prints response
    - Easily expandable for additional commands

## Installation & Execution
### Requirements
- Cygwin (on Windows)
- CMake 3.31
- GCC

### Execution (IDE)
- Use predefined cmake run configurations

### Build process
```bash
  gcc <filename>.c -o <name>
  ```

## Contributors
- **EricZones** - Developer