#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <string>
#include "ChatGroup.h"
#include "ChatHistory.h"

#include "../Shared/Packet.h"
#include "../Shared/Response.h"
/// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")
#define BUFSIZE 1024
#define PORT_NUMBER 7890
#define MAX_CHATS 100

//---------- Message sending functions ----------//

void send_welcome_message(SOCKET ClientSocket)
{
	char WelcomeMessage[100];

	sprintf_s(WelcomeMessage, "[SYSTEM] Welcome to my I/O multiplexing server! Your Session ID is %llu", ClientSocket);

	send_response(ClientSocket, WelcomeMessage);
}

void session_info_message(fd_set ReadFds, SOCKET ClientSocket)
{
	char InfoMessage[100];

	for (int i = 1; i < ReadFds.fd_count; ++i)
	{
		if (ClientSocket == ReadFds.fd_array[i])
		{
			continue;
		}
		sprintf_s(InfoMessage, "[SYSTEM] Already connected client. User ID is %llu", ReadFds.fd_array[i]);

		send_response(ClientSocket, InfoMessage);
	}
}

void send_notice_message(fd_set ReadFds, SOCKET ClientSocket)
{
	char InfoMessage[100];

	for (int i = 1; i < ReadFds.fd_count; ++i)
	{
		if (ClientSocket == ReadFds.fd_array[i])
		{
			continue;
		}

		sprintf_s(InfoMessage, "[SYSTEM] New client has connected. Session ID is %llu", ClientSocket);

		send_response(ReadFds.fd_array[i], InfoMessage);
	}
}

void send_to_all(fd_set ReadFds, char Message[], int CurrentGroupID[], int SenderSlot, SOCKET AccumulatorSockets[])
{
	int GroupID = CurrentGroupID[SenderSlot];

	char FormattedMessage[BUFSIZE];
	sprintf_s(FormattedMessage, BUFSIZE, "[%llu]: %s", AccumulatorSockets[SenderSlot], Message);

	save_chat_history(GroupID, FormattedMessage);

	for (int i = 1; i < ReadFds.fd_count; ++i)
	{
		SOCKET CurrentSocket = ReadFds.fd_array[i];

		int RecipientSlot = -1;

		for (int j = 0; j < FD_SETSIZE; ++j)
		{
			if (AccumulatorSockets[j] == CurrentSocket)
			{
				RecipientSlot = j;
				break;
			}
		}

		if (RecipientSlot == -1)
		{
			continue;
		}

		if (CurrentGroupID[RecipientSlot] != GroupID)
		{
			continue;
		}

		if (CurrentSocket == AccumulatorSockets[SenderSlot])
		{
			char SenderMessage[BUFSIZE];
			sprintf_s(SenderMessage, BUFSIZE, "[YOU]: %s", Message);
			send_response(CurrentSocket, SenderMessage);
		}
		else
		{
			send_response(CurrentSocket, FormattedMessage);
		}
	}
}

void whisper_to_one(fd_set ReadFds, char Message[], int MessageLength, SOCKET ClientSocket)
{
	char TargetSocket[BUFSIZE];
	memset(TargetSocket, '\0', BUFSIZE);
	char WhisperMessage[BUFSIZE];
	memset(WhisperMessage, '\0', BUFSIZE);

	int TargetSocketSize = BUFSIZE;
	int WhisperMessageSize = BUFSIZE;

	packet_parser_data(Message, "TARGET", TargetSocket, TargetSocketSize);
	packet_parser_data(Message, "MSG", WhisperMessage, WhisperMessageSize);

	SOCKET Target = atoi(TargetSocket);

	int FD_Index;

	for (FD_Index = 1; FD_Index < ReadFds.fd_count; ++FD_Index)
	{
		if (ReadFds.fd_array[FD_Index] == Target)
		{
			char Msg1[BUFSIZE];

			sprintf_s(Msg1, "Whisper from %llu: %s", ClientSocket, WhisperMessage);
			send_response(Target, Msg1);

			char Msg2[BUFSIZE];

			sprintf_s(Msg2, "[SYSTEM] Message successfully sent to user. User ID: %llu", Target);
			send_response(ClientSocket, Msg2);

			return;
		}
	}

	char Msg[BUFSIZE];

	sprintf_s(Msg, "[SYSTEM] Failed to send whisper. User not found.");
	send_response(ClientSocket, Msg);
}

void send_user_list(fd_set TempFds, SOCKET ClientSocket)
{
	char UserList[BUFSIZE] = "========== User list ==========\n";

	for (int i = 1; i < TempFds.fd_count; ++i)
	{
		if (ClientSocket == TempFds.fd_array[i])
		{
			continue;
		}

		sprintf_s(UserList + strlen(UserList), sizeof(UserList) - strlen(UserList), " %llu\n", (unsigned long long)TempFds.fd_array[i]);
	}

	sprintf_s(UserList + strlen(UserList), sizeof(UserList) - strlen(UserList), "==============================\n");

	send_response(ClientSocket, UserList);
}

void send_help_message(SOCKET ClientSocket)
{
	char HelpMessage[] =
		"========== Commands ==========\n"
		"/list - List all connected users\n"
		"/help - Show this help message\n"
		"/quit - Disconnect from the server\n"
		"/whisper <user_id> <message> - Send a private message to a specific user\n"
		"/creategroup - Create a group chat\n"
		"/disbandgroup <group_id> - Disband a group chat\n"
		"/invitegroup <group_id> <user_id> - Invite a user to a group chat\n"
		"/selectgroup <group_id> - Sets your current chat group (-1 is Global chat)\n"
		"/kickmember <group_id> <user_id> - Kicks the user from the group\n"
		"==============================\n";

	send_response(ClientSocket, HelpMessage);
}

//---------- Socket Validation ----------//

bool is_socket_connected(SOCKET TargetSocket, SOCKET AccumulatorSockets[])
{
	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (AccumulatorSockets[i] == TargetSocket)
		{
			return true;
		}
	}

	return false;
}

int main(int argc, char** argv)
{
	int Port = PORT_NUMBER;
	WSADATA WsaData;
	SOCKET ServerSocket;
	SOCKADDR_IN ServerAddr;
	unsigned int Index;
	int ClientLen = sizeof(SOCKADDR_IN);
	SOCKET ClientSocket = INVALID_SOCKET;
	SOCKADDR_IN ClientAddr;
	fd_set ReadFds, TempFds;
	TIMEVAL Timeout; // struct timeval timeout;
	char Message[BUFSIZE];
	char Accumulator[FD_SETSIZE][BUFSIZE] = { 0 };
	int AccumulatorLength[FD_SETSIZE] = { 0 };
	SOCKET AccumulatorSockets[FD_SETSIZE];
	ChatGroup Groups[MAX_CHATS];
	int CurrentGroupID[FD_SETSIZE];
	int Return;
	for (int i = 0; i < FD_SETSIZE; i++)
	{
		AccumulatorSockets[i] = INVALID_SOCKET;
	}
	for (int i = 0; i < FD_SETSIZE; i++)
	{
		Groups[i].Active = false;
		Groups[i].GroupID = -1;

		for (int j = 0; j < MAX_CHATS; j++)
		{
			Groups[i].Members[j] = INVALID_SOCKET;
		}
	}
	for (int i = 0; i < FD_SETSIZE; i++)
	{
		CurrentGroupID[i] = -1;
	}
	if (2 == argc)
	{
		Port = atoi(argv[1]);
	}
	printf("Using port number : [%d]\n", Port);
	if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
	{
		printf("WSAStartup() error!\n");
		return 1;
	}
	ServerSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (INVALID_SOCKET == ServerSocket)
	{
		printf("socket() error\n");
		return 1;
	}
	ServerAddr.sin_family = AF_INET;
	ServerAddr.sin_port = htons(Port);
	ServerAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	if (SOCKET_ERROR == bind(ServerSocket, (SOCKADDR*)&ServerAddr,
		sizeof(ServerAddr)))
	{
		printf("bind() error\n");
		closesocket(ServerSocket);
		WSACleanup();
		return 1;
	}
	if (SOCKET_ERROR == listen(ServerSocket, 5))
	{
		printf("listen() error\n");
		closesocket(ServerSocket);
		WSACleanup();
		return 1;
	}
	FD_ZERO(&ReadFds);
	FD_SET(ServerSocket, &ReadFds);
	while (1)
	{
		TempFds = ReadFds;
		Timeout.tv_sec = 5;
		Timeout.tv_usec = 0;
		if (SOCKET_ERROR == (Return = select(0, &TempFds, 0, 0, &Timeout)))
		{ // Select() function returned error.
			printf("select() error\n");
			return 1;
		}
		if (0 == Return)
		{ // Select() function returned by timeout.
			printf("Select returned timeout.\n");
		}
		else if (0 < Return)
		{
			for (Index = 0; Index < TempFds.fd_count; Index++)
			{
				if (TempFds.fd_array[Index] == ServerSocket)
				{ // New connection requested by new client.
					ClientSocket = accept(ServerSocket, (SOCKADDR*)&ClientAddr, &ClientLen);

					if (ClientSocket == INVALID_SOCKET)
					{
						printf("accept() failed. Error: %d\n", WSAGetLastError());
						continue;
					}

					FD_SET(ClientSocket, &ReadFds);

					int ClientSlot = -1;

					for (int i = 0; i < FD_SETSIZE; i++)
					{
						if (AccumulatorSockets[i] == INVALID_SOCKET)
						{
							AccumulatorSockets[i] = ClientSocket;
							ClientSlot = i;
							break;
						}
					}

					if (ClientSlot == -1)
					{
						printf("No available client slots.\n");
						closesocket(ClientSocket);
						FD_CLR(ClientSocket, &ReadFds);
						continue;
					}

					printf("New Client Accepted : Socket Handle [%llu]\n", ClientSocket);

					CurrentGroupID[ClientSlot] = -1;

					send_chat_history(ClientSocket, CurrentGroupID[ClientSlot]);

					send_welcome_message(ClientSocket);
					session_info_message(ReadFds, ClientSocket);
					send_notice_message(ReadFds, ClientSocket);
				}
				else
				{ // Something to read from socket.
					memset(Message, '\0', BUFSIZE);
					Return = recv(TempFds.fd_array[Index], Message, BUFSIZE, 0);
					if (0 == Return)
					{ // Connection closed message has arrived.
						SOCKET DisconnectedSocket = TempFds.fd_array[Index];

						printf("Connection closed :Socket Handle [%llu]\n", DisconnectedSocket);

						remove_client_from_all_groups(Groups, DisconnectedSocket, CurrentGroupID, AccumulatorSockets);

						closesocket(DisconnectedSocket);
						FD_CLR(DisconnectedSocket, &ReadFds);

						for (int i = 0; i < FD_SETSIZE; i++)
						{
							if (AccumulatorSockets[i] == DisconnectedSocket)
							{
								AccumulatorSockets[i] = INVALID_SOCKET;
								AccumulatorLength[i] = 0;
								memset(Accumulator[i], 0, BUFSIZE);
								CurrentGroupID[i] = -1;
								break;
							}
						}
					}
					else if (0 > Return)
					{ // recv() function returned error.
						SOCKET DisconnectedSocket = TempFds.fd_array[Index];

						printf("Exceptional error :Socket Handle [%llu], Error: %d\n", DisconnectedSocket, WSAGetLastError());

						remove_client_from_all_groups(Groups, DisconnectedSocket, CurrentGroupID, AccumulatorSockets);

						closesocket(DisconnectedSocket);
						FD_CLR(DisconnectedSocket, &ReadFds);

						for (int i = 0; i < FD_SETSIZE; i++)
						{
							if (AccumulatorSockets[i] == DisconnectedSocket)
							{
								AccumulatorSockets[i] = INVALID_SOCKET;
								AccumulatorLength[i] = 0;
								memset(Accumulator[i], 0, BUFSIZE);
								CurrentGroupID[i] = -1;
								break;
							}
						}
					}
					else
					{ // Message recevied.
						SOCKET CurrentSocket = TempFds.fd_array[Index];

						int AccumulatorIndex = -1;

						for (int i = 0; i < FD_SETSIZE; i++)
						{
							if (AccumulatorSockets[i] == CurrentSocket)
							{
								AccumulatorIndex = i;
								break;
							}
						}

						if (AccumulatorIndex == -1)
						{
							printf("Failed to find accumulator slot for socket.\n");
							continue;
						}

						if (AccumulatorLength[AccumulatorIndex] + Return >= BUFSIZE)
						{
							closesocket(CurrentSocket);
							FD_CLR(CurrentSocket, &ReadFds);

							AccumulatorSockets[AccumulatorIndex] = INVALID_SOCKET;
							AccumulatorLength[AccumulatorIndex] = 0;
							memset(Accumulator[AccumulatorIndex], 0, BUFSIZE);

							continue;
						}

						memcpy(Accumulator[AccumulatorIndex] + AccumulatorLength[AccumulatorIndex], Message, Return);
						AccumulatorLength[AccumulatorIndex] += Return;
						Accumulator[AccumulatorIndex][AccumulatorLength[AccumulatorIndex]] = '\0';

						while (1)
						{
							char* FirstSpace = strchr(Accumulator[AccumulatorIndex], ' ');

							if (FirstSpace == NULL)
								break;

							char* SecondSpace = strchr(FirstSpace + 1, ' ');

							if (SecondSpace == NULL)
								break;

							int PayloadLength = atoi(FirstSpace + 1);

							int TotalPacketLength = (int)(SecondSpace + 1 - Accumulator[AccumulatorIndex]) + PayloadLength + 1;

							if (AccumulatorLength[AccumulatorIndex] < TotalPacketLength)
								break;

							printf("Packet complete.\n");

							char PacketID[BUFSIZE];
							char PacketData[BUFSIZE];
							int PacketIDLength;
							int DecodedDataLength;
							int PacketLength = packet_decode(Accumulator[AccumulatorIndex], PacketID, PacketIDLength, PacketData, DecodedDataLength);

							if (PacketLength < 0)
							{
								printf("Failed to decode packet.\n");
							}
							else if (0 == strcmp(PacketID, "CHAT"))
							{
								char NewMessage[BUFSIZE];
								memset(NewMessage, '\0', BUFSIZE);

								int NewMessageSize = BUFSIZE;

								packet_parser_data(Message, "MSG", NewMessage, NewMessageSize);

								send_to_all(ReadFds, NewMessage, CurrentGroupID, AccumulatorIndex, AccumulatorSockets);
							}
							else if (0 == strcmp(PacketID, "LIST"))
							{
								send_user_list(ReadFds, TempFds.fd_array[Index]);
							}
							else if (0 == strcmp(PacketID, "HELP"))
							{
								send_help_message(TempFds.fd_array[Index]);
							}
							else if (0 == strcmp(PacketID, "QUIT"))
							{
								SOCKET DisconnectedSocket = TempFds.fd_array[Index];

								printf("Client requested to quit :Socket Handle [%llu]\n", DisconnectedSocket);
								send_response(CurrentSocket, "[SYSTEM] You have disconnected from the server.");

								remove_client_from_all_groups(Groups, DisconnectedSocket, CurrentGroupID, AccumulatorSockets);

								closesocket(DisconnectedSocket);
								FD_CLR(DisconnectedSocket, &ReadFds);

								for (int i = 0; i < FD_SETSIZE; i++)
								{
									if (AccumulatorSockets[i] == DisconnectedSocket)
									{
										AccumulatorSockets[i] = INVALID_SOCKET;
										AccumulatorLength[i] = 0;
										memset(Accumulator[i], 0, BUFSIZE);
										CurrentGroupID[i] = -1;
										break;
									}
								}

								break;
							}
							else if (0 == strcmp(PacketID, "GROUP_CREATE"))
							{
								create_group(Groups, CurrentSocket);
							}
							else if (0 == strcmp(PacketID, "GROUP_DISBAND"))
							{
								char GroupIDStr[BUFSIZE];
								memset(GroupIDStr, '\0', BUFSIZE);

								int GroupIDSize = BUFSIZE;

								packet_parser_data(Message, "GROUPID", GroupIDStr, GroupIDSize);

								int GroupID = atoi(GroupIDStr);

								disband_group(Groups, GroupID, CurrentGroupID, AccumulatorSockets, CurrentSocket);
							}
							else if (0 == strcmp(PacketID, "GROUP_INVITE"))
							{
								char TargetSocket[BUFSIZE];
								memset(TargetSocket, '\0', BUFSIZE);
								char GroupIDStr[BUFSIZE];
								memset(GroupIDStr, '\0', BUFSIZE);

								int TargetSocketSize = BUFSIZE;
								int GroupIDSize = BUFSIZE;

								packet_parser_data(Message, "GROUPID", GroupIDStr, GroupIDSize);
								packet_parser_data(Message, "TARGET", TargetSocket, TargetSocketSize);

								SOCKET Target = atoi(TargetSocket);
								int GroupID = atoi(GroupIDStr);

								invite_group_member(Groups, GroupID, CurrentSocket, Target);
							}
							else if (0 == strcmp(PacketID, "GROUP_SELECT"))
							{
								char GroupIDStr[BUFSIZE];
								memset(GroupIDStr, '\0', BUFSIZE);

								int GroupIDSize = BUFSIZE;

								packet_parser_data(Message, "GROUPID", GroupIDStr, GroupIDSize);

								int GroupID = atoi(GroupIDStr);

								switch_group(CurrentGroupID, AccumulatorIndex, Groups, GroupID, CurrentSocket);
							}
							else if (0 == strcmp(PacketID, "GROUP_LEAVE"))
							{
								char GroupIDStr[BUFSIZE];
								memset(GroupIDStr, '\0', BUFSIZE);

								int GroupIDSize = BUFSIZE;

								packet_parser_data(Message, "GROUPID", GroupIDStr, GroupIDSize);

								int GroupID = atoi(GroupIDStr);

								leave_group(Groups, GroupID, CurrentSocket, CurrentGroupID, AccumulatorIndex, AccumulatorSockets);
							}
							else if (0 == strcmp(PacketID, "GROUP_KICK"))
							{
								char TargetSocket[BUFSIZE];
								memset(TargetSocket, '\0', BUFSIZE);
								char GroupIDStr[BUFSIZE];
								memset(GroupIDStr, '\0', BUFSIZE);

								int TargetSocketSize = BUFSIZE;
								int GroupIDSize = BUFSIZE;

								packet_parser_data(Message, "GROUPID", GroupIDStr, GroupIDSize);
								packet_parser_data(Message, "TARGET", TargetSocket, TargetSocketSize);

								SOCKET Target = atoi(TargetSocket);
								int GroupID = atoi(GroupIDStr);

								int TargetClientSlot = -1;

								for (int i = 0; i < FD_SETSIZE; i++)
								{
									if (AccumulatorSockets[i] == Target)
									{
										TargetClientSlot = i;
										break;
									}
								}

								if (TargetClientSlot != -1)
								{
									kick_group_member(Groups, GroupID, CurrentSocket, Target, CurrentGroupID, TargetClientSlot);
								}
								else
								{
									char ErrorMsg[BUFSIZE];

									sprintf_s(ErrorMsg, BUFSIZE, "Target user is not connected. Target ID: %s", TargetSocket);
									send_response(CurrentSocket, ErrorMsg);
								}
							}
							else if (0 == strcmp(PacketID, "WHISPER"))
							{
								whisper_to_one(ReadFds, PacketData, PayloadLength, TempFds.fd_array[Index]);
							}
							else
							{
								printf("Unknown packet ID: %s\n", PacketID);
							}

							int RemainingLength = AccumulatorLength[AccumulatorIndex] - TotalPacketLength;

							memmove(Accumulator[AccumulatorIndex], Accumulator[AccumulatorIndex] + TotalPacketLength, RemainingLength);

							AccumulatorLength[AccumulatorIndex] = RemainingLength;
							Accumulator[AccumulatorIndex][AccumulatorLength[AccumulatorIndex]] = '\0';
						}
					}
				}
			}
		}
	}
	WSACleanup();
	return 0;
}