#pragma once

#include <winsock2.h>

//---------- Packet sender helper ----------//
void send_response(SOCKET ClientSocket, const char Message[]);

