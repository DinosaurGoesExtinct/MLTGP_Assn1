#include <stdio.h>
#include <string>
#include <string.h>
#include <winsock2.h>
#include <conio.h>
#include <ws2tcpip.h> // for inet_pton()
/// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")
#define BUFSIZE 1024
#define PORT_NUMBER 7890
#define IP_ADDRESS "127.0.0.1"

int packet_add_data(char Buffer[], const char DataName[], const int Value)
{
	size_t Len = strlen(Buffer);
	if (Len >= BUFSIZE) return -1;

	int Written = snprintf(&Buffer[Len], BUFSIZE - Len,
		Len ? " %s=%d" : "%s=%d",            // space only between pairs
		DataName, Value);
	if (Written < 0 || (size_t)Written >= BUFSIZE - Len) return -1;   // didn't fit

	return (int)strlen(Buffer);
}

int packet_add_data(char Buffer[], const char DataName[], const char Value[])
{
	size_t Len = strlen(Buffer);
	if (Len >= BUFSIZE) return -1;

	int Written = snprintf(&Buffer[Len], BUFSIZE - Len,
		Len ? " %s=\"%s\"" : "%s=\"%s\"",
		DataName, Value);
	if (Written < 0 || (size_t)Written >= BUFSIZE - Len) return -1;

	return (int)strlen(Buffer);
}

int packet_parser_get_data(const char Packet[], const char DataName[], std::string& DataString)
{
	DataString.clear();
	size_t NameLen = strlen(DataName);
	const char* Pos = Packet;

	// Find DataName as a whole name: at the start or after a space, and followed by '='.
	while (NULL != (Pos = strstr(Pos, DataName)))
	{
		bool StartOK = (Pos == Packet) || (Pos[-1] == ' ');
		if (StartOK && Pos[NameLen] == '=') break;
		Pos += NameLen;                                  // partial match: keep searching
	}
	if (NULL == Pos) return 0;                          // not in the packet

	Pos += NameLen + 1;                                  // skip "NAME="

	if (*Pos == '"')
	{   // Quoted string: copy up to the closing quote, spaces included.
		++Pos;
		while (*Pos != '\0' && *Pos != '"') DataString.push_back(*Pos++);
	}
	else
	{   // Number: copy up to a space, the trailer or the end.
		while (*Pos != '\0' && *Pos != '>' && *Pos != '\n')
			DataString.push_back(*Pos++);
	}

	return atoi(DataString.c_str());
}

// Number version: returns the value of DataName, or 0 if it isn't in the packet.
int packet_parser_data(const char Packet[], const char DataName[])
{
	std::string DataString;
	return packet_parser_get_data(Packet, DataName, DataString);
}

// String version: copies the value of DataName into Buffer.
// BufferSize: in = size of Buffer, out = string length. Returns the length, or 0 if not found.
int packet_parser_data(const char Packet[], const char DataName[], char Buffer[], int& BufferSize)
{
	std::string DataString;
	packet_parser_get_data(Packet, DataName, DataString);

	if (DataString.empty() || (int)DataString.size() >= BufferSize)   // not found, or won't fit
	{
		if (BufferSize > 0) Buffer[0] = '\0';
		BufferSize = 0;
		return 0;
	}

	strcpy_s(Buffer, BufferSize, DataString.c_str());
	BufferSize = (int)DataString.size();
	return BufferSize;
}

int packet_encode(char Packet[], const int MaxBufferSize, const char PacketID[], const char PacketData[], int PacketLength)
{
	if (PacketLength < 0 || PacketLength > MaxBufferSize) return -1;      // must fit in 3 digits

	int Total = (int)strlen(PacketID) + PacketLength + 7;      // < ID _ 000 _ DATA >
	if (Total + 1 > MaxBufferSize) return -1;                   // +1 for the '\0'

	sprintf_s(Packet, MaxBufferSize, "<%s %03d %.*s>", PacketID, PacketLength, PacketLength, PacketData);

	//printf("encoded Message : %s\n", Packet);

	return Total;                                                // total packet length
}

int packet_decode(const char Packet[], char PacketID[], int& PacketIDLength,
	char PacketData[], int& PacketDataLength)
{
	PacketIDLength = PacketDataLength = 0;

	int Len = (int)strlen(Packet);
	if (Len < 8 || Packet[0] != '<' || Packet[Len - 1] != '>') return -1;   // "<X 000 >" is the smallest

	// 1. Packet ID: from after '<' up to the first space.
	int Pos = 1;
	while (Pos < Len && Packet[Pos] != ' ') ++Pos;
	int IDLen = Pos - 1;
	if (IDLen <= 0 || IDLen >= BUFSIZE || Pos + 5 > Len) return -1;

	// 2. Size: the 3 characters after the ID, followed by a space.
	if (Packet[Pos + 4] != ' ') return -1;
	int Size = atoi(&Packet[Pos + 1]);      // atoi stops at the space

	// 3. Data: everything between the size and the trailer must be exactly Size characters.
	int DataStart = Pos + 5;
	int DataLen = (Len - 1) - DataStart;
	if (DataLen != Size || DataLen >= BUFSIZE) return -1;

	memcpy(PacketID, &Packet[1], IDLen);
	PacketID[IDLen] = '\0';
	memcpy(PacketData, &Packet[DataStart], DataLen);
	PacketData[DataLen] = '\0';

	PacketIDLength = IDLen;
	PacketDataLength = DataLen;
	return DataLen;
}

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

						printf("Packet complete.\n");

						char PacketID[BUFSIZE];
						char PacketData[BUFSIZE];
						int PacketIDLength;
						int DecodedDataLength;

						int PacketLength = packet_decode(Accumulator, PacketID, PacketIDLength, PacketData, DecodedDataLength);

						char NewMessage[BUFSIZE];
						int NewMessageSize = BUFSIZE;

						if (PacketLength < 0)
						{
							printf("Failed to decode packet.\n");
						}
						else if (0 == strcmp(PacketID, "WELCOME") || 0 == strcmp(PacketID, "NOTICE") || 0 == strcmp(PacketID, "INFO") ||
							0 == strcmp(PacketID, "CHAT") || 0 == strcmp(PacketID, "WHISPER_SUCCESS") || 0 == strcmp(PacketID, "LIST") ||
							0 == strcmp(PacketID, "HELP") || 0 == strcmp(PacketID, "WHISPER_FAIL") || 0 == strcmp(PacketID, "GROUP_CREATE_FAIL") ||
							0 == strcmp(PacketID, "GROUP_DISBAND_FAIL") || 0 == strcmp(PacketID, "GROUP_INVITE_SUCCESS") || 0 == strcmp(PacketID, "GROUP_INVITE_FAIL") ||
							0 == strcmp(PacketID, "GROUP_SELECT_FAIL") || 0 == strcmp(PacketID, "GROUP_SELECT_SUCCESS") || 00 == strcmp(PacketID, "GROUP_LEAVE_SUCCESS") ||
							0 == strcmp(PacketID, "GROUP_LEAVE_FAIL") || 0 == strcmp(PacketID, "GROUP_KICK_SUCCESS") || 0 == strcmp(PacketID, "GROUP_KICK_FAIL") ||
							0 == strcmp(PacketID, "GROUP_KICKED"))
						{
							packet_parser_data(PacketData, "MSG", NewMessage, NewMessageSize);

							printf("%s\n", NewMessage);
						}
						else if (0 == strcmp(PacketID, "WHISPER"))
						{
							char Sender[BUFSIZE];
							int SenderLength = BUFSIZE;
							packet_parser_data(PacketData, "SENDER", Sender, SenderLength);
							packet_parser_data(PacketData, "MSG", NewMessage, NewMessageSize);
							printf("Whisper from %s: %s\n", Sender, NewMessage);
						}
						else if (0 == strcmp(PacketID, "GROUP_CREATE_SUCCESS"))
						{
							char GroupID[BUFSIZE];
							int GroupIDLength = BUFSIZE;
							packet_parser_data(PacketData, "GROUPID", GroupID, GroupIDLength);
							printf("Group created successfully with ID: %s\n", GroupID);
						}
						else if (0 == strcmp(PacketID, "GROUP_DISBAND_SUCCESS"))
						{
							char GroupID[BUFSIZE];
							int GroupIDLength = BUFSIZE;
							packet_parser_data(PacketData, "GROUPID", GroupID, GroupIDLength);
							printf("Group has been disbanded. ID: %s\n", GroupID);
						}
						else if (0 == strcmp(PacketID, "GROUP_INVITE_NOTIFY"))
						{
							char GroupID[BUFSIZE];
							int GroupIDLength = BUFSIZE;
							packet_parser_data(PacketData, "GROUPID", GroupID, GroupIDLength);
							printf("You have been added to a group. ID: %s\n", GroupID);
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
