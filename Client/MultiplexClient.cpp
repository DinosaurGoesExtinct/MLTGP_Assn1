#include <stdio.h>
#include <string>
#include <string.h>
#include <winsock2.h>
#include <conio.h>
#include <ws2tcpip.h> // for inet_pton()
#include "../Shared/Packet.h"

/// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")
#define BUFSIZE 1024
#define PORT_NUMBER 7890
#define IP_ADDRESS "127.0.0.1"

void TestInput()
{
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);
	packet_add_data(PacketBuffer, "ATT", 65);
	packet_add_data(PacketBuffer, "DEF", 50);
	packet_add_data(PacketBuffer, "DEX", 60);
	packet_add_data(PacketBuffer, "HP", 92);
	packet_add_data(PacketBuffer, "MSG", "other message!!!");

	printf("test Message : %s\n", PacketBuffer);

	struct _Character_Data {
		int Attack;
		int Defence;
		int Dexterity;
		int HP;
	};
	struct _Character_Data PCData;
	char MessageString[BUFSIZE];
	PCData.Attack = packet_parser_data(PacketBuffer, "ATT");
	PCData.Defence = packet_parser_data(PacketBuffer, "DEF");
	PCData.Dexterity = packet_parser_data(PacketBuffer, "DEX");
	PCData.HP = packet_parser_data(PacketBuffer, "HP");
	int MessageSize = BUFSIZE; // in: buffer size, out: string length
	packet_parser_data(PacketBuffer, "MSG", MessageString, MessageSize);


	printf("Parse ATT: %d, def: %d, DEX: %d, HP:%d, MSG:%s \n", PCData.Attack, PCData.Defence, PCData.Dexterity, PCData.HP, MessageString);

	char Packet[BUFSIZE];
	int PacketDataLength = (int)strlen(PacketBuffer);
	int PacketLength;
	PacketLength = packet_encode(Packet, BUFSIZE,
		"SOMETHINGELSE",
		PacketBuffer, PacketDataLength);

	printf("Encode msg : %s  data:%s   length:%d\n", Packet, PacketBuffer, PacketDataLength);

	char PacketID[BUFSIZE];
	char PacketData[BUFSIZE];
	int PacketIDLength;
	PacketLength = packet_decode(Packet, PacketID, PacketIDLength, PacketData, PacketDataLength);

	printf("decode msg : %s  data:%s   length:%d\n", PacketID, PacketData, PacketDataLength);

}

int main(int argc, char** argv)
{
	int Port = PORT_NUMBER;
	char IPAddress[16] = IP_ADDRESS;
	WSADATA WsaData;
	SOCKET ConnectSocket;
	SOCKADDR_IN ServerAddr;
	int ClientLen = sizeof(SOCKADDR_IN);
	fd_set ReadFds, TempFds;
	TIMEVAL Timeout; // struct timeval timeout;
	char Message[BUFSIZE];
	char Accumulator[BUFSIZE] = { 0 };
	int AccumulatorLength = 0;
	int MessageLen;
	int Return;
	printf("Destination IP Address [%s], Port number [%d]\n", IPAddress, Port);
	if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
	{
		printf("WSAStartup() error!");
		return 1;
	}
	ConnectSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (INVALID_SOCKET == ConnectSocket)
	{
		printf("socket() error");
		return 1;
	}
	///----------------------
	/// The sockaddr_in structure specifies the address family,
	/// IP address, and port of the server to be connected to.
	ServerAddr.sin_family = AF_INET;
	ServerAddr.sin_port = htons(Port);
	inet_pton(AF_INET, IPAddress, &ServerAddr.sin_addr);
	///----------------------
	/// Connect to server.
	Return = connect(ConnectSocket, (SOCKADDR*)&ServerAddr, sizeof(ServerAddr));
	if (Return == SOCKET_ERROR)
	{
		closesocket(ConnectSocket);
		printf("Unable to connect to server: %ld\n", WSAGetLastError());
		WSACleanup();
		return 1;
	}
	FD_ZERO(&ReadFds);
	FD_SET(ConnectSocket, &ReadFds);
	printf("enter messages : ");
	memset(Message, '\0', BUFSIZE);
	MessageLen = 0;
	while (1)
	{
		if (_kbhit())
		{ // To check keyboard input.
			Message[MessageLen] = _getch();
			if (('\n' == Message[MessageLen]) || ('\r' == Message[MessageLen]))
			{ // Send the message to server.
				printf("\n");

				Message[MessageLen] = '\0';

				char PacketBuffer[BUFSIZE];
				memset(PacketBuffer, '\0', BUFSIZE);

				char Packet[BUFSIZE];
				int PacketLength;

				char PacketID[BUFSIZE];

				if (0 == strcmp(Message, "/list"))
				{
					strcpy_s(PacketID, "LIST");
				}
				else if (0 == strcmp(Message, "/help"))
				{
					strcpy_s(PacketID, "HELP");
				}
				else if (0 == strcmp(Message, "/quit"))
				{
					strcpy_s(PacketID, "QUIT");
				}
				else if (0 == strncmp(Message, "/whisper ", 9))
				{
					strcpy_s(PacketID, "WHISPER");

					int MsgPos = 0;
					char TargetSocket[BUFSIZE];

					for (MsgPos = 9; MsgPos < MessageLen && MsgPos - 1 < BUFSIZE - 1; ++MsgPos)
					{
						if (' ' == Message[MsgPos])
							break;
						TargetSocket[MsgPos - 9] = Message[MsgPos];
					}
					TargetSocket[MsgPos - 9] = '\0';

					packet_add_data(PacketBuffer, "TARGET", TargetSocket);
					packet_add_data(PacketBuffer, "MSG", &Message[MsgPos + 1]);
				}
				else if (0 == strcmp(Message, "/creategroup"))
				{
					strcpy_s(PacketID, "GROUP_CREATE");
				}
				else if (0 == strncmp(Message, "/disbandgroup ", 13))
				{
					strcpy_s(PacketID, "GROUP_DISBAND");

					char* FirstSpace = strchr(Message, ' ');

					char* End;
					long GroupID = -1;

					if (FirstSpace != NULL)
					{
						GroupID = strtol(FirstSpace + 1, &End, 10);

						if (End == FirstSpace + 1 || *End != '\0')
						{
							GroupID = -1;
						}
					}

					packet_add_data(PacketBuffer, "GROUPID", (int)GroupID);
				}
				else if (0 == strncmp(Message, "/invitegroup ", 13))
				{
					strcpy_s(PacketID, "GROUP_INVITE");

					char* GroupIDStart = strchr(Message, ' ');
					int TargetSocket;
					int GroupID;

					if (GroupIDStart != NULL)
					{
						char* GroupIDEnd;
						long GroupIDValue = strtol(GroupIDStart, &GroupIDEnd, 10);

						if (GroupIDEnd == GroupIDStart || *GroupIDEnd != ' ')
						{
							GroupID = -2;
							TargetSocket = -1;
						}
						else
						{
							GroupID = (int)GroupIDValue;

							char* TargetStart = strchr(GroupIDEnd, ' ');

							if (TargetStart != NULL)
							{
								char* TargetEnd;

								long TargetSocketValue = strtol(TargetStart, &TargetEnd, 10);

								if (TargetEnd == TargetStart || *TargetEnd != '\0')
								{
									TargetSocket = -1;
								}
								else
								{
									TargetSocket = (int)TargetSocketValue;
								}
							}
							else
							{
								TargetSocket = -1;
							}
						}
					}
					else
					{
						GroupID = -2;
						TargetSocket = -1;
					}

					packet_add_data(PacketBuffer, "GROUPID", GroupID);
					packet_add_data(PacketBuffer, "TARGET", TargetSocket);
				}
				else if (0 == strncmp(Message, "/selectgroup ", 13))
				{
					strcpy_s(PacketID, "GROUP_SELECT");

					char* FirstSpace = strchr(Message, ' ');

					char* End;
					long GroupID = -1;

					if (FirstSpace != NULL)
					{
						GroupID = strtol(FirstSpace + 1, &End, 10);

						if (End == FirstSpace + 1 || *End != '\0')
						{
							GroupID = -1;
						}
					}

					packet_add_data(PacketBuffer, "GROUPID", (int)GroupID);
				}
				else if (0 == strncmp(Message, "/leavegroup ", 12))
				{
					strcpy_s(PacketID, "GROUP_LEAVE");

					char* FirstSpace = strchr(Message, ' ');

					char* End;
					long GroupID = -1;

					if (FirstSpace != NULL)
					{
						GroupID = strtol(FirstSpace + 1, &End, 10);

						if (End == FirstSpace + 1 || *End != '\0')
						{
							GroupID = -1;
						}
					}

					packet_add_data(PacketBuffer, "GROUPID", (int)GroupID);
				}
				else if (0 == strncmp(Message, "/kickmember ", 12))
				{
					strcpy_s(PacketID, "GROUP_KICK");

					char* GroupIDStart = strchr(Message, ' ');
					int TargetSocket;
					int GroupID;

					if (GroupIDStart != NULL)
					{
						char* GroupIDEnd;
						long GroupIDValue = strtol(GroupIDStart, &GroupIDEnd, 10);

						if (GroupIDEnd == GroupIDStart || *GroupIDEnd != ' ')
						{
							GroupID = -2;
							TargetSocket = -1;
						}
						else
						{
							GroupID = (int)GroupIDValue;

							char* TargetStart = strchr(GroupIDEnd, ' ');

							if (TargetStart != NULL)
							{
								char* TargetEnd;

								long TargetSocketValue = strtol(TargetStart, &TargetEnd, 10);

								if (TargetEnd == TargetStart || *TargetEnd != '\0')
								{
									TargetSocket = -1;
								}
								else
								{
									TargetSocket = (int)TargetSocketValue;
								}
							}
							else
							{
								TargetSocket = -1;
							}
						}
					}
					else
					{
						GroupID = -2;
						TargetSocket = -1;
					}

					packet_add_data(PacketBuffer, "GROUPID", GroupID);
					packet_add_data(PacketBuffer, "TARGET", TargetSocket);
					}
				else
				{
					packet_add_data(PacketBuffer, "MSG", Message);
					strcpy_s(PacketID, "CHAT");
				}

				int PacketDataLength = (int)strlen(PacketBuffer);
				PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

				printf("Encoded packet: %s\n", Packet);

				if (PacketLength < 0)
				{
					printf("Error encoding packet\n");
				}
				else
				{
					Return = send(ConnectSocket, Packet, PacketLength, 0);
				}

				if (Return == SOCKET_ERROR)
				{
					printf("send failed: %d\n", WSAGetLastError());
					closesocket(ConnectSocket);
					WSACleanup();
					return 1;
				}
				printf("Bytes Sent: %ld\n", Return);
				MessageLen = 0;
				memset(Message, '\0', BUFSIZE);
			}
			else
			{
				putchar(Message[MessageLen]);
				MessageLen++;
			}
		}
		else
		{
			TempFds = ReadFds;
			Timeout.tv_sec = 0;
			Timeout.tv_usec = 1000;
			if (SOCKET_ERROR == (Return = select(0, &TempFds, 0, 0, &Timeout)))
			{ // Select() function returned error.
				closesocket(ConnectSocket);
				printf("select() error\n");
				return 1;
			}
			else if (0 > Return)
			{
				printf("Select returned error!\n");
			}
			else if (0 < Return)
			{
				memset(Message, '\0', BUFSIZE);
				printf("Select Processed... Something to read\n");
				Return = recv(ConnectSocket, Message, BUFSIZE, 0);
				if (0 > Return)
				{ // recv() function returned error.
					closesocket(ConnectSocket);
					printf("Exceptional error :Socket Handle [%lld]\n", ConnectSocket);
					return 1;
				}
				else if (0 == Return)
				{ // Connection closed message has arrived.
					closesocket(ConnectSocket);
					printf("Connection closed :Socket Handle [%lld]\n", ConnectSocket);
					return 0;
				}
				else
				{ // Message received.
					memcpy(Accumulator + AccumulatorLength, Message, Return);
					AccumulatorLength += Return;
					Accumulator[AccumulatorLength] = '\0';

					while (1)
					{
						char* FirstSpace = strchr(Accumulator, ' ');

						if (FirstSpace == NULL)
							break;

						char* SecondSpace = strchr(FirstSpace + 1, ' ');

						if (SecondSpace == NULL)
							break;

						int PayloadLength = atoi(FirstSpace + 1);

						int TotalPacketLength = (int)(SecondSpace + 1 - Accumulator) + PayloadLength + 1;

						if (AccumulatorLength < TotalPacketLength)
							break;

						char CompletePacket[BUFSIZE];
						memset(CompletePacket, '\0', BUFSIZE);
						memcpy(CompletePacket, Accumulator, TotalPacketLength);

						char PacketID[BUFSIZE];
						char PacketData[BUFSIZE];
						int PacketIDLength;
						int DecodedDataLength;

						int PacketLength = packet_decode(CompletePacket, PacketID, PacketIDLength, PacketData, DecodedDataLength);

						char NewMessage[BUFSIZE];
						int NewMessageSize = BUFSIZE;

						if (PacketLength < 0)
						{
							printf("Failed to decode packet.\n");
						}
						else if (0 == strcmp(PacketID, "RESPONSE"))
						{
							packet_parser_data(PacketData, "MSG", NewMessage, NewMessageSize);
							printf("%s\n", NewMessage);
						}

						printf("Bytes received : %d\n", TotalPacketLength);
						printf("enter messages : ");

						int RemainingLength = AccumulatorLength - TotalPacketLength;
						memmove(Accumulator, Accumulator + TotalPacketLength, RemainingLength);

						AccumulatorLength = RemainingLength;
						Accumulator[AccumulatorLength] = '\0';
					}
				}
			}
		}
	}
	closesocket(ConnectSocket);
	WSACleanup();
	return 0;
}
