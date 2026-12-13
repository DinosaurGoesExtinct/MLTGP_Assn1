#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <string>
/// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")
#define BUFSIZE 1024
#define PORT_NUMBER 7890

struct ChatGroup
{
	bool Active;
	int GroupID;
	SOCKET Members[FD_SETSIZE];
};

//---------- Packet functions ----------//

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

int packet_decode(const char Packet[], char PacketID[], int& PacketIDLength, char PacketData[], int& PacketDataLength)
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

//---------- Message sending functions ----------//

void send_welcome_message(SOCKET ClientSocket)
{
	char WelcomeMessage[100];

	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	sprintf_s(WelcomeMessage, "<Welcome to my I/O multiplexing server! Your Session ID is %lld>", ClientSocket);

	packet_add_data(PacketBuffer, "MSG", WelcomeMessage);
	char Packet[BUFSIZE];
	int PacketDataLength = (int)strlen(PacketBuffer);
	int PacketLength;
	PacketLength = packet_encode(Packet, BUFSIZE, "WELCOME", PacketBuffer, PacketDataLength);

	if (PacketLength < 0)
	{
		printf("Error encoding packet\n");
		return;
	}
	send(ClientSocket, Packet, PacketLength, 0);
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

		char PacketBuffer[BUFSIZE] = { 0 };

		sprintf_s(InfoMessage, "<Already connected client with session ID %lld>", ReadFds.fd_array[i]);

		packet_add_data(PacketBuffer, "MSG", InfoMessage);
		char Packet[BUFSIZE];
		int PacketDataLength = (int)strlen(PacketBuffer);
		int PacketLength;
		PacketLength = packet_encode(Packet, BUFSIZE, "INFO", PacketBuffer, PacketDataLength);

		if (PacketLength < 0)
		{
			printf("Error encoding packet\n");
			return;
		}

		send(ClientSocket, Packet, PacketLength, 0);
	}
}

void send_notice_message(fd_set ReadFds, SOCKET ClientSocket)
// send info of new incomer to previous connected clients.
{
	char InfoMessage[100];

	for (int i = 1; i < ReadFds.fd_count; ++i)
	{
		if (ClientSocket == ReadFds.fd_array[i])
		{
			continue;
		}

		char PacketBuffer[BUFSIZE] = { 0 };

		sprintf_s(InfoMessage, "<New client has connected. Session ID is %lld>", ClientSocket);

		packet_add_data(PacketBuffer, "MSG", InfoMessage);
		char Packet[BUFSIZE];
		int PacketDataLength = (int)strlen(PacketBuffer);
		int PacketLength;
		PacketLength = packet_encode(Packet, BUFSIZE, "NOTICE", PacketBuffer, PacketDataLength);

		if (PacketLength < 0)
		{
			printf("Error encoding packet\n");
			return;
		}

		send(ReadFds.fd_array[i], Packet, PacketLength, 0);
	}
}

void send_to_all(fd_set ReadFds, char Message[], int MessageLength, int CurrentGroupID[], int SenderSlot, SOCKET AccumulatorSockets[])
{
	int GroupID = CurrentGroupID[SenderSlot];

	for (int i = 1; i < ReadFds.fd_count; ++i)
	{
		SOCKET CurrentSocket = ReadFds.fd_array[i];

		int RecipientSlot = -1;

		for (int j = 0; j < FD_SETSIZE; j++)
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

		send(CurrentSocket, Message, MessageLength, 0);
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
			char PacketBuffer[BUFSIZE];
			memset(PacketBuffer, '\0', BUFSIZE);

			char SenderSocket[BUFSIZE];
			sprintf_s(SenderSocket, "%llu", ClientSocket);

			packet_add_data(PacketBuffer, "SENDER", SenderSocket);
			packet_add_data(PacketBuffer, "MSG", WhisperMessage);

			char Packet[BUFSIZE];
			int PacketDataLength = (int)strlen(PacketBuffer);

			int PacketLength = packet_encode(Packet, BUFSIZE, "WHISPER", PacketBuffer, PacketDataLength);

			if (PacketLength < 0)
			{
				printf("Error encoding whisper packet.\n");
				return;
			}

			send(Target, Packet, PacketLength, 0);

			char ResponseBuffer[BUFSIZE];
			memset(ResponseBuffer, '\0', BUFSIZE);

			packet_add_data(ResponseBuffer, "MSG", "Message successfully sent.");

			char ResponsePacket[BUFSIZE];
			int ResponseDataLength = (int)strlen(ResponseBuffer);

			int ResponseLength = packet_encode(ResponsePacket, BUFSIZE, "WHISPER_SUCCESS", ResponseBuffer, ResponseDataLength);

			if (ResponseLength > 0) send(ClientSocket, ResponsePacket, ResponseLength, 0);

			return;
		}
	}

	char FailBuffer[BUFSIZE];
	memset(FailBuffer, '\0', BUFSIZE);
	packet_add_data(FailBuffer, "MSG", "Failed to send whisper. User not found.");

	char FailPacket[BUFSIZE];
	int FailDataLength = (int)strlen(FailBuffer);

	int FailLength = packet_encode(FailPacket, BUFSIZE, "WHISPER_FAIL", FailBuffer, FailDataLength);

	if (FailLength > 0) send(ClientSocket, FailPacket, FailLength, 0);
}

void send_user_list(fd_set TempFds, SOCKET ClientSocket)
{
	char UserList[BUFSIZE] = "Connected users:";

	for (int i = 1; i < TempFds.fd_count; ++i)
	{
		if (ClientSocket == TempFds.fd_array[i])
		{
			continue;
		}

		sprintf_s(UserList + strlen(UserList), sizeof(UserList) - strlen(UserList), " %llu", (unsigned long long)TempFds.fd_array[i]);
	}
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	packet_add_data(PacketBuffer, "MSG", UserList);
	char Packet[BUFSIZE];
	int PacketDataLength = (int)strlen(PacketBuffer);
	int PacketLength;
	PacketLength = packet_encode(Packet, BUFSIZE, "LIST", PacketBuffer, PacketDataLength);

	if (PacketLength < 0)
	{
		printf("Error encoding packet\n");
		return;
	}
	send(ClientSocket, Packet, PacketLength, 0);
}

void send_help_message(SOCKET ClientSocket)
{
	char HelpMessage[] =
		"Available commands:\n"
		"/list - List all connected users\n"
		"/help - Show this help message\n"
		"/quit - Disconnect from the server\n"
		"/whisper <session_id> <message> - Send a private message to a specific user\n"
		"/creategroup - Create a group chat\n"
		"/disbandgroup <group_id> - Disband a group chat\n"
		"/invitegroup <group_id> <session_id> - Invite a user to a group chat\n"
		"/selectgroup <group_id> - Sets your current chat group (-1 is Global chat)\n"
		"/kickmember <group_id> <session_id> - Kicks the user from the group\n";

	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	packet_add_data(PacketBuffer, "MSG", HelpMessage);
	char Packet[BUFSIZE];
	int PacketDataLength = (int)strlen(PacketBuffer);
	int PacketLength;
	PacketLength = packet_encode(Packet, BUFSIZE, "HELP", PacketBuffer, PacketDataLength);

	if (PacketLength < 0)
	{
		printf("Error encoding packet\n");
		return;
	}
	send(ClientSocket, Packet, PacketLength, 0);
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

//---------- Group chat functions ----------//

int find_group_slot(ChatGroup Groups[])
{
	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (Groups[i].Active == false)
		{
			return i;
		}
	}

	return -1;
}

int find_group(ChatGroup Groups[], int GroupID)
{
	if (GroupID < 0 || GroupID >= FD_SETSIZE)
	{
		return -1;
	}

	if (Groups[GroupID].Active == false)
	{
		return -1;
	}

	return GroupID;
}

bool is_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		return false;
	}

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (Groups[GroupSlot].Members[i] == ClientSocket)
		{
			return true;
		}
	}

	return false;
}

bool add_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		return false;
	}

	if (is_group_member(Groups, GroupID, ClientSocket))
	{
		return false;
	}

	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];
	int PacketLength;

	char PacketID[BUFSIZE];

	strcpy_s(PacketID, "GROUP_INVITE_NOTIFY");
	packet_add_data(PacketBuffer, "GROUPID", GroupID);

	int PacketDataLength = (int)strlen(PacketBuffer);
	PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (Groups[GroupSlot].Members[i] == INVALID_SOCKET)
		{
			Groups[GroupSlot].Members[i] = ClientSocket;
			send(ClientSocket, Packet, PacketLength, 0);
			return true;
		}
	}

	return false;
}

bool remove_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		return false;
	}

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (Groups[GroupSlot].Members[i] == ClientSocket)
		{
			Groups[GroupSlot].Members[i] = INVALID_SOCKET;
			return true;
		}
	}

	return false;
}

bool disband_group(ChatGroup Groups[], int GroupID, int CurrentGroupID[], SOCKET AccumulatorSockets[])
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		return false;
	}

	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];
	int PacketLength;

	char PacketID[BUFSIZE];

	strcpy_s(PacketID, "GROUP_DISBAND_SUCCESS");
	packet_add_data(PacketBuffer, "GROUPID", GroupID);

	int PacketDataLength = (int)strlen(PacketBuffer);
	PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		SOCKET MemberSocket = Groups[GroupSlot].Members[i];

		if (MemberSocket == INVALID_SOCKET)
		{
			continue;
		}

		for (int j = 0; j < FD_SETSIZE; j++)
		{
			if (AccumulatorSockets[j] == MemberSocket)
			{
				if (CurrentGroupID[j] == GroupID)
				{
					CurrentGroupID[j] = -1;
				}
				Groups[GroupSlot].Members[i] = INVALID_SOCKET;
				send(MemberSocket, Packet, PacketLength, 0);
				break;
			}
		}

		Groups[GroupSlot].Members[i] = INVALID_SOCKET;
	}

	Groups[GroupSlot].Active = false;
	Groups[GroupSlot].GroupID = -1;

	return true;
}

void remove_client_from_all_groups(ChatGroup Groups[], SOCKET ClientSocket)
{
	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (Groups[i].Active)
		{
			remove_group_member(Groups, i, ClientSocket);
		}
	}
}

bool switch_group(int CurrentGroupID[], int ClientSlot, ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];
	int PacketLength;

	char PacketID[BUFSIZE];

	if (GroupID != -1)
	{
		if (find_group(Groups, GroupID) == -1)
		{
			strcpy_s(PacketID, "GROUP_SELECT_FAIL");
			packet_add_data(PacketBuffer, "MSG", "Group does not exist.");

			int PacketDataLength = (int)strlen(PacketBuffer);
			PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

			send(ClientSocket, Packet, PacketLength, 0);
			return false;
		}

		if (!is_group_member(Groups, GroupID, ClientSocket))
		{
			strcpy_s(PacketID, "GROUP_SELECT_FAIL");
			packet_add_data(PacketBuffer, "MSG", "You are not a member of this group.");

			int PacketDataLength = (int)strlen(PacketBuffer);
			PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

			send(ClientSocket, Packet, PacketLength, 0);
			return false;
		}
	}

	CurrentGroupID[ClientSlot] = GroupID;

	strcpy_s(PacketID, "GROUP_SELECT_SUCCESS");
	packet_add_data(PacketBuffer, "MSG", "You have successfully joined the group.");

	int PacketDataLength = (int)strlen(PacketBuffer);
	PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

	send(ClientSocket, Packet, PacketLength, 0);

	return true;
}

int create_group(ChatGroup Groups[], SOCKET ClientSocket)
{
	int GroupSlot = find_group_slot(Groups);

	if (GroupSlot == -1)
	{
		return -1;
	}

	Groups[GroupSlot].Active = true;
	Groups[GroupSlot].GroupID = GroupSlot;

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		Groups[GroupSlot].Members[i] = INVALID_SOCKET;
	}

	Groups[GroupSlot].Members[0] = ClientSocket;

	return GroupSlot;
}

bool is_group_admin(ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		return false;
	}

	return Groups[GroupSlot].Members[0] == ClientSocket;
}

bool leave_group(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, int CurrentGroupID[], int ClientSlot, SOCKET AccumulatorSockets[])
{
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];
	int PacketLength;

	char PacketID[BUFSIZE];

	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		strcpy_s(PacketID, "GROUP_LEAVE_FAIL");
		packet_add_data(PacketBuffer, "MSG", "Group does not exist.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (!is_group_member(Groups, GroupID, ClientSocket))
	{
		strcpy_s(PacketID, "GROUP_LEAVE_FAIL");
		packet_add_data(PacketBuffer, "MSG", "You are not a member of this group.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (is_group_admin(Groups, GroupID, ClientSocket))
	{
		return disband_group(Groups, GroupID, CurrentGroupID, AccumulatorSockets);
	}

	if (remove_group_member(Groups, GroupID, ClientSocket))
	{
		if (CurrentGroupID[ClientSlot] == GroupID)
		{
			CurrentGroupID[ClientSlot] = -1;
		}

		strcpy_s(PacketID, "GROUP_LEAVE_SUCCESS");
		packet_add_data(PacketBuffer, "MSG", "You have left the group successfully.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);
		return true;
	}

	return false;
}

bool kick_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, SOCKET TargetSocket, int CurrentGroupID[], int TargetClientSlot)
{
	char PacketBuffer[BUFSIZE];
	memset(PacketBuffer, '\0', BUFSIZE);

	char Packet[BUFSIZE];
	int PacketLength;

	char PacketID[BUFSIZE];

	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		strcpy_s(PacketID, "GROUP_KICK_FAIL");
		packet_add_data(PacketBuffer, "MSG", "Group does not exist.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (!is_group_member(Groups, GroupID, ClientSocket))
	{
		strcpy_s(PacketID, "GROUP_KICK_FAIL");
		packet_add_data(PacketBuffer, "MSG", "You are not a member of this group.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (!is_group_admin(Groups, GroupID, ClientSocket))
	{
		strcpy_s(PacketID, "GROUP_KICK_FAIL");
		packet_add_data(PacketBuffer, "MSG", "You do not have permission to kick members.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (!is_group_member(Groups, GroupID, TargetSocket))
	{
		strcpy_s(PacketID, "GROUP_KICK_FAIL");
		packet_add_data(PacketBuffer, "MSG", "Target user is not a member of this group.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (ClientSocket == TargetSocket)
	{
		strcpy_s(PacketID, "GROUP_KICK_FAIL");
		packet_add_data(PacketBuffer, "MSG", "You cannot kick yourself.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		return false;
	}

	if (remove_group_member(Groups, GroupID, TargetSocket))
	{
		if (CurrentGroupID[TargetClientSlot] == GroupID)
		{
			CurrentGroupID[TargetClientSlot] = -1;
		}

		strcpy_s(PacketID, "GROUP_KICK_SUCCESS");
		packet_add_data(PacketBuffer, "MSG", "Member kicked successfully.");

		int PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(ClientSocket, Packet, PacketLength, 0);

		memset(PacketBuffer, '\0', BUFSIZE);
		memset(Packet, '\0', BUFSIZE);

		strcpy_s(PacketID, "GROUP_KICKED");
		packet_add_data(PacketBuffer, "MSG", "You have been kicked from the group.");

		PacketDataLength = (int)strlen(PacketBuffer);
		PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

		send(TargetSocket, Packet, PacketLength, 0);

		return true;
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
	ChatGroup Groups[FD_SETSIZE];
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

		for (int j = 0; j < FD_SETSIZE; j++)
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
					FD_SET(ClientSocket, &ReadFds);

					for (int i = 0; i < FD_SETSIZE; i++)
					{
						if (AccumulatorSockets[i] == INVALID_SOCKET && ClientSocket != INVALID_SOCKET)
						{
							AccumulatorSockets[i] = ClientSocket;
							break;
						}
					}

					printf("New Client Accepted : Socket Handle [%llu]\n", ClientSocket);

					send_welcome_message(ClientSocket);
					session_info_message(ReadFds, ClientSocket); // send previous connected clients info to this new connected client.
					send_notice_message(ReadFds, ClientSocket); // send this new connected client info to all previous connected clients.
				}
				else
				{ // Something to read from socket.
					memset(Message, '\0', BUFSIZE);
					Return = recv(TempFds.fd_array[Index], Message, BUFSIZE, 0);
					if (0 == Return)
					{ // Connection closed message has arrived.
						closesocket(TempFds.fd_array[Index]);
						printf("Connection closed :Socket Handle [%llu]\n", TempFds.fd_array[Index]);
						FD_CLR(TempFds.fd_array[Index], &ReadFds);

						for (int i = 0; i < FD_SETSIZE; i++)
						{
							if (AccumulatorSockets[i] == TempFds.fd_array[Index])
							{
								AccumulatorSockets[i] = INVALID_SOCKET;
								AccumulatorLength[i] = 0;
								memset(Accumulator[i], 0, BUFSIZE);
								break;
							}
						}
					}
					else if (0 > Return)
					{ // recv() function returned error.
						closesocket(TempFds.fd_array[Index]);
						printf("Exceptional error :Socket Handle [%llu]\n", TempFds.fd_array[Index]);
						FD_CLR(TempFds.fd_array[Index], &ReadFds);

						for (int i = 0; i < FD_SETSIZE; i++)
						{
							if (AccumulatorSockets[i] == TempFds.fd_array[Index])
							{
								AccumulatorSockets[i] = INVALID_SOCKET;
								AccumulatorLength[i] = 0;
								memset(Accumulator[i], 0, BUFSIZE);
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
								send_to_all(ReadFds, Message, TotalPacketLength, CurrentGroupID, AccumulatorIndex, AccumulatorSockets);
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
								closesocket(TempFds.fd_array[Index]);
								printf("Client requested to quit :Socket Handle [%llu]\n", TempFds.fd_array[Index]);
								FD_CLR(TempFds.fd_array[Index], &ReadFds);

								for (int i = 0; i < FD_SETSIZE; i++)
								{
									if (AccumulatorSockets[i] == TempFds.fd_array[Index])
									{
										AccumulatorSockets[i] = INVALID_SOCKET;
										AccumulatorLength[i] = 0;
										memset(Accumulator[i], 0, BUFSIZE);
										break;
									}
								}
								break;
							}
							else if (0 == strcmp(PacketID, "GROUP_CREATE"))
							{
								int GroupID = create_group(Groups, CurrentSocket);

								char PacketBuffer[BUFSIZE];
								memset(PacketBuffer, '\0', BUFSIZE);

								char Packet[BUFSIZE];
								int PacketLength;

								char PacketID[BUFSIZE];

								if (GroupID == -1)
								{
									strcpy_s(PacketID, "GROUP_CREATE_FAIL");
									packet_add_data(PacketBuffer, "MSG", "Failed to create group.");
								}
								else
								{
									strcpy_s(PacketID, "GROUP_CREATE_SUCCESS");
									packet_add_data(PacketBuffer, "GROUPID", GroupID);
								}

								int PacketDataLength = (int)strlen(PacketBuffer);
								PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

								send(CurrentSocket, Packet, PacketLength, 0);
							}
							else if (0 == strcmp(PacketID, "GROUP_DISBAND"))
							{
								char PacketBuffer[BUFSIZE];
								memset(PacketBuffer, '\0', BUFSIZE);

								char Packet[BUFSIZE];
								int PacketLength;

								char PacketID[BUFSIZE];

								char GroupIDStr[BUFSIZE];
								memset(GroupIDStr, '\0', BUFSIZE);

								int GroupIDSize = BUFSIZE;

								packet_parser_data(Message, "GROUPID", GroupIDStr, GroupIDSize);

								int GroupID = atoi(GroupIDStr);

								if (find_group(Groups, GroupID) == -1)
								{
									strcpy_s(PacketID, "GROUP_DISBAND_FAIL");
									packet_add_data(PacketBuffer, "MSG", "Group does not exist.");
								}
								else if (!is_group_admin(Groups, GroupID, CurrentSocket))
								{
									strcpy_s(PacketID, "GROUP_DISBAND_FAIL");
									packet_add_data(PacketBuffer, "MSG", "You do not have permission to disband this group.");
								}
								else
								{
									disband_group(Groups, GroupID, CurrentGroupID, AccumulatorSockets);
								}

								int PacketDataLength = (int)strlen(PacketBuffer);
								PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

								send(CurrentSocket, Packet, PacketLength, 0);
							}
							else if (0 == strcmp(PacketID, "GROUP_INVITE"))
							{
								char PacketBuffer[BUFSIZE];
								memset(PacketBuffer, '\0', BUFSIZE);

								char Packet[BUFSIZE];
								int PacketLength;

								char PacketID[BUFSIZE];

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

								if (find_group(Groups, GroupID) != -1)
								{
									if (is_group_admin(Groups, GroupID, CurrentSocket))
									{
										if (is_socket_connected(Target, AccumulatorSockets))
										{
											bool added = add_group_member(Groups, GroupID, Target);

											if (!added)
											{
												strcpy_s(PacketID, "GROUP_INVITE_FAIL");
												packet_add_data(PacketBuffer, "MSG", "Failed to add member to group.");
											}
											else
											{
												strcpy_s(PacketID, "GROUP_INVITE_SUCCESS");
												packet_add_data(PacketBuffer, "MSG", "Member added to group successfully.");
											}
										}
										else
										{
											strcpy_s(PacketID, "GROUP_INVITE_FAIL");
											packet_add_data(PacketBuffer, "MSG", "User does not exist.");
										}
									}
									else
									{
										strcpy_s(PacketID, "GROUP_INVITE_FAIL");
										packet_add_data(PacketBuffer, "MSG", "You do not have permission to invite others to this group.");
									}
								}
								else
								{
									strcpy_s(PacketID, "GROUP_INVITE_FAIL");
									packet_add_data(PacketBuffer, "MSG", "Group does not exist.");
								}

								int PacketDataLength = (int)strlen(PacketBuffer);
								PacketLength = packet_encode(Packet, BUFSIZE, PacketID, PacketBuffer, PacketDataLength);

								send(CurrentSocket, Packet, PacketLength, 0);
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
								char PacketBuffer[BUFSIZE];
								memset(PacketBuffer, '\0', BUFSIZE);

								char Packet[BUFSIZE];
								int PacketLength;

								char PacketID[BUFSIZE];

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

								kick_group_member(Groups, GroupID, CurrentSocket, Target, CurrentGroupID, TargetClientSlot);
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