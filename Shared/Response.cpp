#include "Response.h"

#include <stdio.h>
#include <string.h>
#include <string>

#include "../Shared/Packet.h"
#define BUFSIZE 1024
#define MAX_CHATS 100
#define MAX_HISTORY 15

//---------- Packet sender helper ----------//
void send_response(SOCKET ClientSocket, const char Message[])
{
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];
	int PacketLength;

	char PacketID[BUFSIZE];

	strcpy_s(PacketID, "RESPONSE");
	;
	packet_add_data(PacketBuffer, "MSG", Message);

	int PacketDataLength = (int)strlen(PacketBuffer);
	PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

    if (PacketLength <= 0)
    {
        printf("Failed to encode response packet.\n");
    }

    int BytesSent = send(ClientSocket, Packet, PacketLength, 0);

    if (BytesSent == SOCKET_ERROR)
    {
        printf("Failed to send response. Error: %d\n", WSAGetLastError());
    }

    if (BytesSent == 0)
    {
        printf("Connection closed while sending response.\n");
    }

    if (BytesSent < PacketLength)
    {
        printf("Response partially sent. Bytes sent: %d / %d\n", BytesSent, PacketLength);
    }
}
