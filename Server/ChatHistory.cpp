#include "ChatHistory.h"
#include "../Shared/Response.h"
#include "../Shared/Packet.h"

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
		for (int i = 0; i < MAX_HISTORY - 1; ++i)
		{
			strcpy_s(ChatHistory[HistoryIndex][i], BUFSIZE, ChatHistory[HistoryIndex][i + 1]);
		}

		ChatHistoryCount[HistoryIndex]--;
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

	send_history_packet(ClientSocket, "HISTORY_START", "");

	int StartIndex = ChatHistoryCount[HistoryIndex] - MAX_HISTORY;

	if (StartIndex < 0)
	{
		StartIndex = 0;
	}

	for (int i = StartIndex; i < ChatHistoryCount[HistoryIndex]; ++i)
	{
		send_history_packet(ClientSocket, "HISTORY_DATA", ChatHistory[HistoryIndex][i]);
	}

	send_history_packet(ClientSocket, "HISTORY_END", "");
}

void send_history_packet(SOCKET ClientSocket, const char PacketID[], const char Message[])
{
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];

	packet_add_data(PacketBuffer, "MSG", Message);

	int PacketDataLength = (int)strlen(PacketBuffer);
	int PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

	if (PacketLength <= 0)
	{
		printf("Failed to encode history packet.\n");
		return;
	}

	int BytesSent = send(ClientSocket, Packet, PacketLength, 0);

	if (BytesSent == SOCKET_ERROR)
	{
		printf("Failed to send history packet. Error: %d\n", WSAGetLastError());
	}
}