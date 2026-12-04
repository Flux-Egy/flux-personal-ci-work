// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 GO-style communicator popup: Messages | Friends (from GeneralsOnline genonline-client v2026.11, GPL)
// A top-level popup opened from the communicator icon next to the profile badge. Friends tab: add a friend by name, incoming
// requests (Accept / Decline), ONLINE and OFFLINE sections, a per-friend action menu. Messages tab: conversation list and a
// chat pane. Conversations come from GXConversationSource objects: the built-in one drives 1:1 chat on Flux's Social interface,
// and the realtime workstream can add group conversations with GXCommunicatorAddSource().

#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"
#include <cstdint>
#include <vector>

/** One conversation entry shown in the left list of the Messages tab. */
struct GXConversationInfo
{
	int64_t id = -1;          ///< unique within its source (the friend's user id for 1:1 chat)
	UnicodeString title;
	Bool group = FALSE;
	Bool online = FALSE;      ///< 1:1: the friend is online
	Bool unread = FALSE;
	Bool canSend = TRUE;
};

/** One line of a conversation. */
struct GXConversationLine
{
	UnicodeString sender;     ///< empty for system lines
	UnicodeString text;
	Bool mine = FALSE;
};

/** A provider of conversations. The communicator owns no chat state itself, it only asks the sources. */
class GXConversationSource
{
public:
	virtual ~GXConversationSource() {}
	/** Conversations to list (the source decides which: for 1:1 chat, friends with a history or an opened chat). */
	virtual void listConversations(std::vector<GXConversationInfo> &out) = 0;
	/** The lines of a conversation, oldest first. */
	virtual void getLines(int64_t id, std::vector<GXConversationLine> &out) = 0;
	/** Sends text to a conversation; FALSE when it could not be sent. */
	virtual Bool send(int64_t id, const UnicodeString &text) = 0;
	/** The user has the conversation open: clear its unread state. */
	virtual void markRead(int64_t id) = 0;
	/** TRUE when the source can start a conversation with a friend (the "+ New chat" picker). Groups: return FALSE. */
	virtual Bool startWithUser(int64_t userId) { (void)userId; return FALSE; }
};

/** Registers an additional source (groups). The source must outlive the communicator or be removed again. */
void GXCommunicatorAddSource(GXConversationSource *source);
void GXCommunicatorRemoveSource(GXConversationSource *source);

/** Opens/closes the popup, right edge and top in 800x600 layout units (the communicator button's bottom). */
void GXCommunicatorToggle(int rightUnits, int topUnits);
void GXCommunicatorOpen(int rightUnits, int topUnits, Bool messagesTab = FALSE, int64_t openWithUser = -1);
void GXCommunicatorClose();
bool GXCommunicatorIsOpen();
/** The screen is going away: destroys the popup windows and frees the strings. Called from GXUserSectionHide. */
void GXCommunicatorShutdown();

/** Add a friend typed as Name or Name#tag. Resolves the name against the recent players and the current room/lobby members
 *  (the service API adds by user id only). Returns TRUE when a request was sent; otherwise errorText says why.
 *  TODO(server lookup): a name-to-id endpoint would let this work for players who were never met. */
bool GXCommunicatorAddFriendByName(const UnicodeString &name, UnicodeString &resultText);
