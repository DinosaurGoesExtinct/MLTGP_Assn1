#pragma once

#include <winsock2.h>

struct ChatGroup
{
	bool Active;
	int GroupID;
	SOCKET Members[FD_SETSIZE];
};

//---------- Helper Functions ----------//
int find_group_slot(ChatGroup Groups[]);
int find_group(ChatGroup Groups[], int GroupID);

bool is_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket);
bool is_group_admin(ChatGroup Groups[], int GroupID, SOCKET ClientSocket);

bool add_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket);
bool remove_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket);
void remove_client_from_all_groups(ChatGroup Groups[], SOCKET ClientSocket, int CurrentGroupID[], SOCKET AccumulatorSockets[]);

//---------- High level Functions ----------//
int create_group(ChatGroup Groups[], SOCKET ClientSocket);
bool disband_group(ChatGroup Groups[], int GroupID, int CurrentGroupID[], SOCKET AccumulatorSockets[], SOCKET ClientSocket);
bool switch_group(int CurrentGroupID[], int ClientSlot, ChatGroup Groups[], int GroupID, SOCKET ClientSocket);

bool leave_group(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, int CurrentGroupID[], int ClientSlot, SOCKET AccumulatorSockets[]);
bool kick_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, SOCKET TargetSocket, int CurrentGroupID[], int TargetClientSlot);
bool invite_group_member(ChatGroup Groups[], int GroupID, SOCKET ClientSocket, SOCKET TargetSocket);