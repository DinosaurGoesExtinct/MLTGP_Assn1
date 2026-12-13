#include "ChatHistory.h"
#include "../Shared/Response.h"

#include <string.h>
#include <string>
#include <winsock2.h>

char ChatHistory[MAX_CHATS + 1][MAX_HISTORY][BUFSIZE] = { 0 };
int ChatHistoryCount[MAX_CHATS + 1] = { 0 };

//---------- Chat History ----------//
void save_chat_history(int GroupID, char Message[])
{
	int HistoryIndex = GroupID + 1;

	if (HistoryIndex < 0 || HistoryIndex >= MAX_CHATS + 1)
	{
		return;
	}

	if (ChatHistoryCount[HistoryIndex] >= MAX_HISTORY)
	{
		return;
	}

	strcpy_s(ChatHistory[HistoryIndex][ChatHistoryCount[HistoryIndex]], BUFSIZE, Message);

	ChatHistoryCount[HistoryIndex]++;
}

void send_chat_history(SOCKET ClientSocket, int GroupID)
{
	int HistoryIndex = GroupID + 1;

	if (HistoryIndex < 0 || HistoryIndex >= MAX_CHATS + 1)
	{
		return;
	}

	int StartIndex = ChatHistoryCount[HistoryIndex] - MAX_HISTORY;

	if (StartIndex < 0)
	{
		StartIndex = 0;
	}

	for (int i = StartIndex; i < ChatHistoryCount[HistoryIndex]; ++i)
	{
		send_response(ClientSocket, ChatHistory[HistoryIndex][i]);
	}
}