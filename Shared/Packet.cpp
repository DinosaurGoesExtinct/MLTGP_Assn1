#include "Packet.h"

#include <stdio.h>
#include <stdlib.h>

#define BUFSIZE 1024

//---------- Packet Functions ----------//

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
