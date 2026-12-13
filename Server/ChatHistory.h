#pragma once

#include <winsock2.h>

#define MAX_CHATS 100
#define MAX_HISTORY 20
#define BUFSIZE 1024

extern char ChatHistory[MAX_CHATS + 1][MAX_HISTORY][BUFSIZE];
extern int ChatHistoryCount[MAX_CHATS + 1];

void save_chat_history(int GroupID, char Message[]);
void send_chat_history(SOCKET ClientSocket, int GroupID);
void send_history_packet(SOCKET ClientSocket, const char PacketID[], const char Message[]);

