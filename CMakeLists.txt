cmake_minimum_required(VERSION 3.31)
project(MessageBroker C)

set(CMAKE_C_STANDARD 23)

add_executable(Broker broker.c)
add_executable(Publisher publisher.c)
add_executable(Publisher2 publisher2.c)
add_executable(Subscriber subscriber.c)
add_executable(Status status.c)