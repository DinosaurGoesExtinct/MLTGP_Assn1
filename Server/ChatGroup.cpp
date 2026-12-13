#include <stdio.h>
#include <string.h>
#include <string>

#include "ChatGroup.h"
#include "ChatHistory.h"
#include "../Shared/Packet.h"
#include "../Shared/Response.h"

#define BUFSIZE 1024
#define MAX_CHAT 100

//---------- Helper Functions ----------//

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
bool is_group_admin(ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		return false;
	}

	return Groups[GroupSlot].Members[0] == ClientSocket;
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

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		if (Groups[GroupSlot].Members[i] == INVALID_SOCKET)
		{
			Groups[GroupSlot].Members[i] = ClientSocket;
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
void remove_client_from_all_groups(ChatGroup Groups[], SOCKET ClientSocket, int CurrentGroupID[], SOCKET AccumulatorSockets[])
{
	for (int i = 0; i < MAX_CHATS; i++)
	{
		if (Groups[i].Active && is_group_member(Groups, Groups[i].GroupID, ClientSocket))
		{
			if (is_group_admin(Groups, Groups[i].GroupID, ClientSocket))
			{
				disband_group(Groups, Groups[i].GroupID, CurrentGroupID, AccumulatorSockets, ClientSocket);
			}
			else
			{
				remove_group_member(Groups, Groups[i].GroupID, ClientSocket);
			}
		}
	}
}

//---------- High level Functions ----------//

int create_group(ChatGroup Groups[], SOCKET ClientSocket)
{
	int GroupSlot = find_group_slot(Groups);

	if (GroupSlot == -1)
	{
		send_response(ClientSocket, "[SYSTEM] Failed to create group. Maximum number of groups reached.");
		return -1;
	}

	Groups[GroupSlot].Active = true;
	Groups[GroupSlot].GroupID = GroupSlot;

	for (int i = 0; i < FD_SETSIZE; i++)
	{
		Groups[GroupSlot].Members[i] = INVALID_SOCKET;
	}

	Groups[GroupSlot].Members[0] = ClientSocket;

	char Msg[BUFSIZE];

	sprintf_s(Msg, BUFSIZE, "[SYSTEM] Group created successfully. Group ID: %d", GroupSlot);
	send_response(ClientSocket, Msg);

	return GroupSlot;
}
bool disband_group(ChatGroup Groups[], int GroupID, int CurrentGroupID[], SOCKET AccumulatorSockets[], SOCKET ClientSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		send_response(ClientSocket, "[SYSTEM] Group does not exist.");
		return false;
	}

	if (!is_group_admin(Groups, GroupID, ClientSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You do not have permission to disband this group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
		return false;
	}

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
					send_chat_history(MemberSocket, -1);
				}
				Groups[GroupSlot].Members[i] = INVALID_SOCKET;

				char Msg[BUFSIZE];

				sprintf_s(Msg, BUFSIZE, "[SYSTEM] Group has been disbanded. Group ID: %d", GroupID);
				send_response(MemberSocket, Msg);

				break;
			}
		}

		Groups[GroupSlot].Members[i] = INVALID_SOCKET;
	}

	int HistoryIndex = GroupID + 1;

	if (HistoryIndex >= 0 && HistoryIndex < MAX_CHATS + 1)
	{
		memset(ChatHistory[HistoryIndex], 0, sizeof(ChatHistory[HistoryIndex]));
		ChatHistoryCount[HistoryIndex] = 0;
	}

	Groups[GroupSlot].Active = false;
	Groups[GroupSlot].GroupID = -1;

	return true;
}
bool switch_group(int CurrentGroupID[], int ClientSlot, ChatGroup Groups[], int GroupID, SOCKET ClientSocket)
{
	if (GroupID != -1)
	{
		if (find_group(Groups, GroupID) == -1)
		{
			send_response(ClientSocket, "[SYSTEM] Group does not exist.");
			return false;
		}

		if (!is_group_member(Groups, GroupID, ClientSocket))
		{
			char Msg[BUFSIZE];

			sprintf_s(Msg, BUFSIZE, "[SYSTEM] You are not a member of this group. Group ID: %d", GroupID);
			send_response(ClientSocket, Msg);

			return false;
		}
	}

	CurrentGroupID[ClientSlot] = GroupID;

	send_chat_history(ClientSocket, GroupID);
	if (GroupID == -1)
	{
		send_response(ClientSocket, "[SYSTEM] You have switched to global chat.");
	}
	else
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You have switched group chats. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
	}

	return true;
}

bool leave_group(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, int CurrentGroupID[], int ClientSlot, SOCKET AccumulatorSockets[])
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		send_response(ClientSocket, "[SYSTEM] Group does not exist.");

		return false;
	}

	if (!is_group_member(Groups, GroupID, ClientSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You are not a member of this group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
		return false;
	}

	if (is_group_admin(Groups, GroupID, ClientSocket))
	{
		return disband_group(Groups, GroupID, CurrentGroupID, AccumulatorSockets, ClientSocket);
	}

	if (remove_group_member(Groups, GroupID, ClientSocket))
	{
		if (CurrentGroupID[ClientSlot] == GroupID)
		{
			CurrentGroupID[ClientSlot] = -1;
			send_chat_history(ClientSocket, -1);
		}

		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You have successfully left the group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
		return true;
	}

	return false;
}
bool kick_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, SOCKET TargetSocket, int CurrentGroupID[], int TargetClientSlot)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		send_response(ClientSocket, "[SYSTEM] Group does not exist.");
		return false;
	}

	if (!is_group_member(Groups, GroupID, ClientSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You are not a member of this group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
		return false;
	}

	if (!is_group_admin(Groups, GroupID, ClientSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You do not have permission to kick members in this group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);

		return false;
	}

	if (!is_group_member(Groups, GroupID, TargetSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] This user is not a member. User ID: %llu", TargetSocket);
		send_response(ClientSocket, Msg);
		return false;
	}

	if (ClientSocket == TargetSocket)
	{
		send_response(ClientSocket, "[SYSTEM] You cannot kick yourself.");
		return false;
	}

	if (TargetClientSlot == -1)
	{
		send_response(ClientSocket, "[SYSTEM] Target user is not connected.");
		return false;
	}

	if (remove_group_member(Groups, GroupID, TargetSocket))
	{
		if (CurrentGroupID[TargetClientSlot] == GroupID)
		{
			CurrentGroupID[TargetClientSlot] = -1;
			send_chat_history(TargetSocket, -1);
		}

		char Msg1[BUFSIZE];

		sprintf_s(Msg1, BUFSIZE, "[SYSTEM] You have kicked this member from the group. User ID: %llu",TargetSocket);
		send_response(ClientSocket, Msg1);

		char Msg2[BUFSIZE];

		sprintf_s(Msg2, BUFSIZE, "[SYSTEM] You have been kicked from this group. Group ID: %d", GroupID);
		send_response(TargetSocket, Msg2);

		return true;
	}

	return false;
}
bool invite_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, SOCKET TargetSocket)
{
	int GroupSlot = find_group(Groups, GroupID);

	if (GroupSlot == -1)
	{
		send_response(ClientSocket, "[SYSTEM] Group does not exist.");
		return false;
	}

	if (!is_group_member(Groups, GroupID, ClientSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You are not a member of this group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
		return false;
	}

	if (!is_group_admin(Groups, GroupID, ClientSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] You do not have permission to invite members to this group. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
		return false;
	}	

	if (is_group_member(Groups, GroupID, TargetSocket))
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] This user is already a member. User ID: %llu", TargetSocket);
		send_response(ClientSocket, Msg);

		return false;
	}

	if (add_group_member(Groups, GroupID, TargetSocket))
	{
		char Msg1[BUFSIZE];

		sprintf_s(Msg1, BUFSIZE, "[SYSTEM] Successfully invited user. User ID: %llu", TargetSocket);
		send_response(ClientSocket, Msg1);

		char Msg2[BUFSIZE];

		sprintf_s(Msg2, BUFSIZE, "[SYSTEM] You have been invited to a group. Group ID: %d", GroupID);
		send_response(TargetSocket, Msg2);
		return true;
	}
	else
	{
		char Msg[BUFSIZE];

		sprintf_s(Msg, BUFSIZE, "[SYSTEM] Failed to invite, group may be full. Group ID: %d", GroupID);
		send_response(ClientSocket, Msg);
	}

	return false;
}
