// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 GO-style communicator popup: Messages | Friends (from GeneralsOnline genonline-client v2026.11, GPL)
// Drawn and driven by its own top-level windows (a full-screen catcher so a tap outside closes it, the popup, and two text entry
// children). Everything is tap based: a tap = select, dragging a list scrolls it, no hover dependence.

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXCommunicator.h"
#include "GameClient/GXUIKit.h"
#include "GameClient/GXUIDraw.h"

#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GadgetTextEntry.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Mouse.h"
#include "GameNetwork/GameSpyOverlay.h"
#include "GameNetwork/GameSpy/PersistentStorageDefs.h"
#include "GameNetwork/GeneralsOnline/NGMP_interfaces.h"
#include "GameNetwork/GeneralsOnline/NGMP_include.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_Init.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_SocialInterface.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_RoomsInterface.h"
#include "GameNetwork/GeneralsOnline/OnlineServices_LobbyInterface.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{

// 800x600 layout units
constexpr Int POP_W_FRIENDS = 300;
constexpr Int POP_W_MESSAGES = 540;
constexpr Int POP_H = 420;
constexpr Int PAD = 8;
constexpr Int HEADER_H = 30;
constexpr Int TABS_H = 26;
constexpr Int ADD_H = 26;
constexpr Int NOTICE_H = 14;
constexpr Int FOOTER_H = 18;
constexpr Int SECT_H = 22;
constexpr Int ROW_H = 30;
constexpr Int REQ_H = 36;
constexpr Int BTN_H = 22;
constexpr Int LIST_W = 164;
constexpr Int ENTRY_H = 26;
constexpr Int CLOSE_SIZE = 20;
constexpr Int MENU_W = 130;
constexpr Int MENU_ROW = 24;
constexpr Int REFRESH_MS = 400;
constexpr Int REFETCH_MS = 20000;
constexpr size_t MAX_LINES = 80;

enum Tab { TAB_MESSAGES = 0, TAB_FRIENDS = 1 };

enum HitKind
{
	HIT_CLOSE, HIT_TAB, HIT_ADD, HIT_SECTION, HIT_ACCEPT, HIT_DECLINE, HIT_FRIEND, HIT_CONV, HIT_NEWCHAT, HIT_PICK, HIT_SEND
};

enum MenuAction { MENU_MESSAGE, MENU_PROFILE, MENU_REMOVE, MENU_IGNORE };

struct Hit
{
	GXRect r;
	Int kind = 0;
	int64_t id = -1;
	Int arg = 0;
};

struct ConvRow
{
	Int source = 0;
	GXConversationInfo info;
};

// ---------------------------------------------------------------------------------------------------------------------
// The built-in 1:1 source on Flux's Social interface
// ---------------------------------------------------------------------------------------------------------------------
NGMP_OnlineServices_SocialInterface *social()
{
	return NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_SocialInterface>();
}

std::string lowerAscii(std::string text)
{
	for (char &c : text)
	{
		c = (char)tolower((unsigned char)c);
	}
	return text;
}

class DirectSource : public GXConversationSource
{
public:
	std::set<int64_t> m_opened;
	std::set<int64_t> m_unread;
	std::map<int64_t, size_t> m_seen;
	int64_t m_active = -1;

	std::string nameOf(int64_t id)
	{
		NGMP_OnlineServices_SocialInterface *s = social();
		if (s != nullptr)
		{
			auto friends = s->GetCachedFriendsList();
			auto it = friends.find(id);
			if (it != friends.end())
			{
				return it->second.display_name;
			}
			auto recent = s->GetRecentlyPlayedWithList();
			auto it2 = recent.find(id);
			if (it2 != recent.end())
			{
				return it2->second.display_name;
			}
		}
		return std::string("#") + std::to_string(id);
	}

	// Called when the popup opens: chat that arrived while it was closed shows as unread.
	void snapshotUnread()
	{
		NGMP_OnlineServices_SocialInterface *s = social();
		if (s == nullptr)
		{
			return;
		}
		for (auto &kv : s->GetCachedFriendsList())
		{
			if (s->GetNumberUnreadChatMessagesForUser(kv.first) > 0)
			{
				m_unread.insert(kv.first);
			}
			s->ClearUnreadChatMessagesForUser(kv.first);
		}
	}

	void listConversations(std::vector<GXConversationInfo> &out) override
	{
		NGMP_OnlineServices_SocialInterface *s = social();
		if (s == nullptr)
		{
			return;
		}
		auto friends = s->GetCachedFriendsList();
		std::set<int64_t> ids = m_opened;
		for (auto &kv : friends)
		{
			if (!s->GetChatMessagesForUser(kv.first).empty())
			{
				ids.insert(kv.first);
			}
		}
		for (int64_t id : m_unread)
		{
			ids.insert(id);
		}
		for (int64_t id : ids)
		{
			const size_t count = s->GetChatMessagesForUser(id).size();
			if (id == m_active)
			{
				m_seen[id] = count;
				m_unread.erase(id);
			}
			else
			{
				auto seen = m_seen.find(id);
				if (seen == m_seen.end())
				{
					m_seen[id] = count;
				}
				else if (count > seen->second)
				{
					m_unread.insert(id);
					seen->second = count;
				}
			}
			GXConversationInfo info;
			info.id = id;
			info.title = GXUIFromUtf8(nameOf(id));
			auto f = friends.find(id);
			info.online = f != friends.end() && f->second.online;
			info.unread = m_unread.count(id) > 0;
			info.canSend = f != friends.end();
			out.push_back(info);
		}
		std::stable_sort(out.begin(), out.end(), [](const GXConversationInfo &a, const GXConversationInfo &b) {
			if (a.unread != b.unread) return a.unread;
			if (a.online != b.online) return a.online;
			return wcscasecmp(a.title.str(), b.title.str()) < 0;
		});
	}

	void getLines(int64_t id, std::vector<GXConversationLine> &out) override
	{
		NGMP_OnlineServices_SocialInterface *s = social();
		NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
		if (s == nullptr)
		{
			return;
		}
		const std::vector<UnicodeString> messages = s->GetChatMessagesForUser(id);
		UnicodeString mine(auth != nullptr ? auth->GetDisplayNameW().c_str() : L"");
		const size_t first = messages.size() > MAX_LINES ? messages.size() - MAX_LINES : 0;
		for (size_t i = first; i < messages.size(); ++i)
		{
			// The service formats "Name: text"; anything else is a system line (e.g. "This user is not online").
			const UnicodeString &full = messages[i];
			GXConversationLine line;
			const WideChar *sep = wcsstr(full.str(), L": ");
			const Int index = sep != nullptr ? (Int)(sep - full.str()) : -1;
			if (index > 0 && index <= 40)
			{
				for (Int c = 0; c < index; ++c)
				{
					line.sender.concat(full.getCharAt(c));
				}
				line.text = UnicodeString(sep + 2);
				line.mine = (wcscasecmp(line.sender.str(), mine.str()) == 0);
			}
			else
			{
				line.text = full;
			}
			out.push_back(line);
		}
	}

	Bool send(int64_t id, const UnicodeString &text) override
	{
		std::shared_ptr<WebSocket> pWS = NGMP_OnlineServicesManager::GetWebSocket();
		if (pWS == nullptr)
		{
			return FALSE;
		}
		UnicodeString copy = text;
		pWS->SendData_FriendMessage(copy, id);
		return TRUE;
	}

	void markRead(int64_t id) override
	{
		m_active = id;
		m_unread.erase(id);
		NGMP_OnlineServices_SocialInterface *s = social();
		if (s != nullptr)
		{
			s->ClearUnreadChatMessagesForUser(id);
		}
	}

	Bool startWithUser(int64_t userId) override
	{
		m_opened.insert(userId);
		return TRUE;
	}
};

DirectSource s_direct;
std::vector<GXConversationSource *> s_sources;

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------
GameWindow *s_catcher = nullptr;
GameWindow *s_popup = nullptr;
GameWindow *s_entryChat = nullptr;
GameWindow *s_entryAdd = nullptr;
DisplayString *s_textTitle = nullptr;
DisplayString *s_textRegular = nullptr;
DisplayString *s_textSmall = nullptr;
DisplayString *s_textTiny = nullptr;
DisplayString *s_textBody = nullptr;

Int s_rightUnits = 792;
Int s_topUnits = 40;
Int s_tab = TAB_FRIENDS;
Bool s_onlineOpen = TRUE;
Bool s_offlineOpen = TRUE;
Bool s_picker = FALSE;
Int s_activeSource = -1;
int64_t s_activeId = -1;
Int s_scrollFriends = 0, s_scrollList = 0, s_scrollChat = 0;
Int s_maxFriends = 0, s_maxList = 0, s_maxChat = 0;
GXRect s_rectFriends, s_rectList, s_rectChat;

std::vector<Hit> s_hits;
std::vector<Hit> s_menuHits;
GXRect s_popRect;
Bool s_menuOpen = FALSE;
int64_t s_menuId = -1;
GXRect s_menuAnchor;

std::vector<FriendsEntry> s_friends;
std::vector<FriendsEntry> s_requests;
std::vector<ConvRow> s_convs;
std::vector<GXConversationLine> s_lines;
Int s_onlineCount = 0;

typedef std::chrono::steady_clock Clock;
Clock::time_point s_nextRefresh;
Clock::time_point s_nextRefetch;
Clock::time_point s_noticeUntil;
UnicodeString s_notice;
Bool s_noticeGood = TRUE;

Bool s_pressed = FALSE;
Bool s_dragged = FALSE;
Int s_downX = 0, s_downY = 0, s_lastY = 0;
Bool s_wantChatEntry = FALSE;
Bool s_wantAddEntry = FALSE;

UnicodeString text(const char *key, const WideChar *fallback)
{
	return TheGameText->FETCH_OR_SUBSTITUTE(key, fallback);
}

void setNotice(const UnicodeString &message, Bool good)
{
	s_notice = message;
	s_noticeGood = good;
	s_noticeUntil = Clock::now() + std::chrono::seconds(6);
}

void scheduleRefetch(Int delayMs)
{
	s_nextRefetch = Clock::now() + std::chrono::milliseconds(delayMs);
}

GXConversationSource *sourceAt(Int index)
{
	return (index >= 0 && index < (Int)s_sources.size()) ? s_sources[index] : nullptr;
}

void closeAll()
{
	if (s_entryChat != nullptr || s_entryAdd != nullptr || s_popup != nullptr || s_catcher != nullptr)
	{
		// children go with the popup
		s_entryChat = nullptr;
		s_entryAdd = nullptr;
		if (s_popup != nullptr)
		{
			TheWindowManager->winDestroy(s_popup);
			s_popup = nullptr;
		}
		if (s_catcher != nullptr)
		{
			TheWindowManager->winDestroy(s_catcher);
			s_catcher = nullptr;
		}
	}
	s_hits.clear();
	s_menuHits.clear();
	s_menuOpen = FALSE;
	s_activeSource = -1;
	s_activeId = -1;
	s_direct.m_active = -1;
}

void leaveRealtime()
{
	NGMP_OnlineServices_SocialInterface *s = social();
	if (s != nullptr)
	{
		s->DeregisterForRealtimeServiceUpdates();
	}
}

void refreshData()
{
	NGMP_OnlineServices_SocialInterface *s = social();
	s_friends.clear();
	s_requests.clear();
	s_onlineCount = 0;
	if (s != nullptr)
	{
		for (auto &kv : s->GetCachedFriendsList())
		{
			s_friends.push_back(kv.second);
			if (kv.second.online)
			{
				++s_onlineCount;
			}
		}
		for (auto &kv : s->GetCachedRequestsList())
		{
			s_requests.push_back(kv.second);
		}
		std::sort(s_friends.begin(), s_friends.end(), [](const FriendsEntry &a, const FriendsEntry &b) {
			return lowerAscii(a.display_name) < lowerAscii(b.display_name);
		});
		std::sort(s_requests.begin(), s_requests.end(), [](const FriendsEntry &a, const FriendsEntry &b) {
			return lowerAscii(a.display_name) < lowerAscii(b.display_name);
		});
	}
	s_convs.clear();
	for (Int i = 0; i < (Int)s_sources.size(); ++i)
	{
		std::vector<GXConversationInfo> list;
		s_sources[i]->listConversations(list);
		for (const GXConversationInfo &info : list)
		{
			ConvRow row;
			row.source = i;
			row.info = info;
			s_convs.push_back(row);
		}
	}
	s_lines.clear();
	if (GXConversationSource *source = sourceAt(s_activeSource))
	{
		if (s_tab == TAB_MESSAGES)
		{
			source->markRead(s_activeId);
		}
		source->getLines(s_activeId, s_lines);
	}
}

void openConversation(Int sourceIndex, int64_t id)
{
	s_tab = TAB_MESSAGES;
	s_picker = FALSE;
	s_activeSource = sourceIndex;
	s_activeId = id;
	s_scrollChat = 0;
	s_nextRefresh = Clock::time_point();
	if (GXConversationSource *source = sourceAt(sourceIndex))
	{
		source->markRead(id);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------------------------------------------------
UnicodeString trimmed(UnicodeString value)
{
	value.trim();
	return value;
}

void submitChat()
{
	GXConversationSource *source = sourceAt(s_activeSource);
	if (source == nullptr || s_entryChat == nullptr)
	{
		return;
	}
	UnicodeString input = trimmed(GadgetTextEntryGetText(s_entryChat));
	if (input.isEmpty())
	{
		return;
	}
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 a conversation the source says cannot be sent to (a former friend): say so instead
	for (const ConvRow &c : s_convs)
	{
		if (c.source == s_activeSource && c.info.id == s_activeId && !c.info.canSend)
		{
			setNotice(text("GUI:GOCommunicatorNotFriend", L"You are not friends with this player any more, so you cannot message them."), FALSE);
			return;
		}
	}
	if (source->send(s_activeId, input))
	{
		GadgetTextEntrySetText(s_entryChat, UnicodeString::TheEmptyString);
		s_scrollChat = 0;
	}
	else
	{
		setNotice(text("GUI:GOCommunicatorSendFailed", L"Could not send. Check your connection."), FALSE);
	}
}

void submitAdd()
{
	if (s_entryAdd == nullptr)
	{
		return;
	}
	UnicodeString input = trimmed(GadgetTextEntryGetText(s_entryAdd));
	if (input.isEmpty())
	{
		return;
	}
	UnicodeString result;
	const Bool ok = GXCommunicatorAddFriendByName(input, result);
	setNotice(result, ok);
	if (ok)
	{
		GadgetTextEntrySetText(s_entryAdd, UnicodeString::TheEmptyString);
	}
}

void runMenu(Int action, int64_t id)
{
	NGMP_OnlineServices_SocialInterface *s = social();
	switch (action)
	{
	case MENU_MESSAGE:
		s_direct.startWithUser(id);
		openConversation(0, id);
		break;
	case MENU_PROFILE:
	{
		const UnicodeString name = GXUIFromUtf8(s_direct.nameOf(id));
		GXCommunicatorClose();
		SetLookAtPlayer(id, name);
		GameSpyOpenOverlay(GSOVERLAY_PLAYERINFO);
		break;
	}
	case MENU_REMOVE:
		if (s != nullptr)
		{
			s->RemoveFriend(id);
			scheduleRefetch(900);
			setNotice(text("GUI:GOCommunicatorFriendRemoved", L"Friend removed."), TRUE);
		}
		break;
	case MENU_IGNORE:
		if (s != nullptr)
		{
			if (s->IsUserIgnored(id))
			{
				s->UnignoreUser(id);
			}
			else
			{
				s->IgnoreUser(id);
			}
			s->GetBlockList(nullptr);
		}
		break;
	}
}

void onTap(Int x, Int y)
{
	if (s_menuOpen)
	{
		for (const Hit &hit : s_menuHits)
		{
			if (hit.r.contains(x, y))
			{
				const int64_t id = s_menuId;
				s_menuOpen = FALSE;
				runMenu(hit.arg, id);
				return;
			}
		}
		s_menuOpen = FALSE;
		return;
	}
	for (size_t i = s_hits.size(); i-- > 0;)
	{
		const Hit hit = s_hits[i];
		if (!hit.r.contains(x, y))
		{
			continue;
		}
		NGMP_OnlineServices_SocialInterface *s = social();
		switch (hit.kind)
		{
		case HIT_CLOSE:
			GXCommunicatorClose();
			return;
		case HIT_TAB:
			s_tab = hit.arg;
			s_picker = FALSE;
			s_nextRefresh = Clock::time_point();
			return;
		case HIT_ADD:
			submitAdd();
			return;
		case HIT_SECTION:
			if (hit.arg == 1) s_onlineOpen = !s_onlineOpen; else s_offlineOpen = !s_offlineOpen;
			return;
		case HIT_ACCEPT:
			if (s != nullptr)
			{
				s->AcceptPendingRequest(hit.id);
				scheduleRefetch(900);
			}
			return;
		case HIT_DECLINE:
			if (s != nullptr)
			{
				s->RejectPendingRequest(hit.id);
				scheduleRefetch(900);
			}
			return;
		case HIT_FRIEND:
			s_menuOpen = TRUE;
			s_menuId = hit.id;
			s_menuAnchor = hit.r;
			return;
		case HIT_CONV:
			openConversation(hit.arg, hit.id);
			return;
		case HIT_NEWCHAT:
			s_picker = !s_picker;
			return;
		case HIT_PICK:
			s_direct.startWithUser(hit.id);
			openConversation(0, hit.id);
			return;
		case HIT_SEND:
			submitChat();
			return;
		}
	}
}

void scrollAt(Int x, Int y, Int deltaPixels, Bool fromWheel)
{
	// deltaPixels > 0 scrolls the content up (list shows later items); chat counts from the bottom, so it is inverted.
	if (s_rectFriends.contains(x, y) && s_tab == TAB_FRIENDS)
	{
		s_scrollFriends = (std::max)(0, (std::min)(s_maxFriends, s_scrollFriends + deltaPixels));
	}
	else if (s_rectList.contains(x, y) && s_tab == TAB_MESSAGES)
	{
		s_scrollList = (std::max)(0, (std::min)(s_maxList, s_scrollList + deltaPixels));
	}
	else if (s_rectChat.contains(x, y) && s_tab == TAB_MESSAGES)
	{
		s_scrollChat = (std::max)(0, (std::min)(s_maxChat, s_scrollChat - deltaPixels));
	}
	(void)fromWheel;
}

// ---------------------------------------------------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------------------------------------------------
const Color white() { return GameMakeColor(255, 255, 255, 255); }

void drawButton(const GXRect &r, const UnicodeString &label, Bool hot)
{
	GXUIDrawKitButton(r.left, r.top, r.width(), r.height(), hot);
	UnicodeString up = GXUIUpper(label);
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 a label wider than its button ends in "..." (it was cut on both sides)
	const Int room = r.width() - GXUIScaleX(8);
	if (GXUITextWidth(s_textSmall, up) > room)
	{
		std::wstring t(up.str());
		while (!t.empty())
		{
			t.pop_back();
			UnicodeString c(t.c_str());
			c.concat(L"...");
			if (GXUITextWidth(s_textSmall, c) <= room) { up = c; break; }
		}
	}
	const Int w = GXUITextWidth(s_textSmall, up);
	const Int h = GXUITextHeight(s_textSmall);
	GXUIDrawText(s_textSmall, up, r.left + (r.width() - w) / 2, r.top + (r.height() - h) / 2, r.right, GXUIKitTextColor(hot));
}

void addHit(const GXRect &r, Int kind, int64_t id = -1, Int arg = 0)
{
	Hit hit;
	hit.r = r;
	hit.kind = kind;
	hit.id = id;
	hit.arg = arg;
	s_hits.push_back(hit);
}

// Name plus the muted "#tag" part
Int drawName(DisplayString *font, const UnicodeString &name, Int x, Int y, Int limit, Color color)
{
	UnicodeString namePart(name);
	UnicodeString tagPart;
	const WideChar *hash = wcschr(name.str(), L'#');
	if (hash != nullptr)
	{
		const Int index = (Int)(hash - name.str());
		namePart = UnicodeString(L"");
		for (Int i = 0; i < index; ++i) namePart.concat(name.getCharAt(i));
		for (Int i = index; i < name.getLength(); ++i) tagPart.concat(name.getCharAt(i));
	}
	const Int nameWidth = GXUITextWidth(font, namePart);
	GXUIDrawText(font, namePart, x, y, limit, color);
	if (!tagPart.isEmpty())
	{
		GXUIDrawText(font, tagPart, x + nameWidth, y, limit, GXUIColorMuted());
		return nameWidth + GXUITextWidth(font, tagPart);
	}
	return nameWidth;
}

// Entry windows: our own look, the gadget keeps the editing.
void drawEntry(GameWindow *window, WinInstanceData *)
{
	Int x, y, w, h;
	window->winGetScreenPosition(&x, &y);
	window->winGetSize(&w, &h);
	const Bool focused = TheWindowManager->winGetFocus() == window;
	TheDisplay->drawFillRect(x, y, w, h, GameMakeColor(10, 13, 34, 255));
	GXUIDrawFrame(focused ? GXUIKitTextColor(TRUE) : GXUIColorLine(), x, y, w, h);
	if (s_textSmall == nullptr)
	{
		return;
	}
	const UnicodeString value = GadgetTextEntryGetText(window);
	const Int pad = GXUIScaleX(6);
	const Int innerLeft = x + pad;
	const Int innerRight = x + w - pad;
	const Int th = GXUITextHeight(s_textSmall);
	const Int ty = y + (h - th) / 2;
	if (value.isEmpty())
	{
		const UnicodeString hint = (window == s_entryChat)
			? text("GUI:GOCommunicatorEnterToChat", L"Press Enter to chat")
			: text("GUI:GOCommunicatorAddHint", L"Add a friend as Name#tag");
		GXUIDrawText(s_textSmall, hint, innerLeft, ty, innerRight, GXUIColorMuted());
		return;
	}
	const Int tw = GXUITextWidth(s_textSmall, value);
	const Int tx = tw > innerRight - innerLeft ? innerRight - tw : innerLeft;
	IRegion2D clip;
	clip.lo.x = innerLeft;
	clip.lo.y = y;
	clip.hi.x = innerRight;
	clip.hi.y = y + h;
	s_textSmall->setClipRegion(&clip);
	s_textSmall->draw(tx, ty, white(), GameMakeColor(0, 0, 0, 255));
	if (focused && ((Clock::now().time_since_epoch() / std::chrono::milliseconds(500)) % 2 == 0))
	{
		const Int cx = (std::min)(innerRight, tx + tw);
		TheDisplay->drawFillRect(cx + 1, ty, (std::max)(1, GXUIScaleX(1)), th, white());
	}
}

WindowMsgHandledType inputEntry(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	// Enter never leaks to the screen behind: the gadget turns the soft keyboard's Return into GEM_EDIT_DONE for the popup,
	// a hardware Enter key is swallowed here.
	if (msg == GWM_CHAR && (mData1 == KEY_ENTER || mData1 == KEY_KPENTER))
	{
		return MSG_HANDLED;
	}
	return GadgetTextEntryInput(window, msg, mData1, mData2);
}

GameWindow *makeEntry(GameWindow *parent)
{
	WinInstanceData inst;
	inst.init();
	inst.m_style = GWS_ENTRY_FIELD | GWS_MOUSE_TRACK;
	EntryData data;
	memset(&data, 0, sizeof(data));
	data.maxTextLen = 120;
	GameWindow *entry = TheWindowManager->gogoGadgetTextEntry(parent, WIN_STATUS_ENABLED | WIN_STATUS_HIDDEN, 0, 0, GXUIScaleX(100), GXUIScaleY(ENTRY_H), &inst, &data, GXUIFont(11, FALSE), FALSE);
	if (entry != nullptr)
	{
		GadgetTextEntrySetText(entry, UnicodeString::TheEmptyString);
		entry->winSetDrawFunc(drawEntry);
		entry->winSetInputFunc(inputEntry);
	}
	return entry;
}

void placeEntry(GameWindow *entry, const GXRect &r, Bool &wanted)
{
	if (entry == nullptr)
	{
		return;
	}
	entry->winSetPosition(r.left - s_popRect.left, r.top - s_popRect.top);
	entry->winSetSize(r.width(), r.height());
	wanted = TRUE;
}

// ---------------------------------------------------------------------------------------------------------------------
// Friends tab
// ---------------------------------------------------------------------------------------------------------------------
struct FriendItem
{
	Int kind = 0; // 0 section requests, 1 section online, 2 section offline, 3 request, 4 online friend, 5 offline friend, 6 empty hint
	const FriendsEntry *entry = nullptr;
	Int height = 0;
};

void drawFriendsTab(const GXRect &body, const MouseIO *mouse)
{
	const Int pad = GXUIScaleX(PAD);
	const Int gap = GXUIScaleY(4);
	Int y = body.top + gap;

	// Add row
	GXRect addBtn;
	addBtn.right = body.right - pad;
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 as wide as its label (at most half the row): "ADD FRIEN" was cut
	const Int addTextW = GXUITextWidth(s_textSmall, GXUIUpper(text("GUI:GOAddFriend", L"Add friend"))) + GXUIScaleX(16);
	addBtn.left = addBtn.right - (std::min)((std::max)(GXUIScaleX(76), addTextW), (body.right - body.left) / 2);
	addBtn.top = y;
	addBtn.bottom = y + GXUIScaleY(ADD_H);
	GXRect entryRect;
	entryRect.left = body.left + pad;
	entryRect.right = addBtn.left - GXUIScaleX(6);
	entryRect.top = y;
	entryRect.bottom = addBtn.bottom;
	placeEntry(s_entryAdd, entryRect, s_wantAddEntry);
	drawButton(addBtn, text("GUI:GOAddFriend", L"Add friend"), addBtn.contains(mouse->pos.x, mouse->pos.y));
	addHit(addBtn, HIT_ADD);
	y = addBtn.bottom + gap;

	// Notice line
	const Int noticeH = GXUIScaleY(NOTICE_H);
	if (Clock::now() < s_noticeUntil && !s_notice.isEmpty())
	{
		GXUIDrawText(s_textTiny, s_notice, body.left + pad, y, body.right - pad, s_noticeGood ? GameMakeColor(120, 230, 150, 255) : GameMakeColor(255, 130, 120, 255));
	}
	y += noticeH;

	const Int footerH = GXUIScaleY(FOOTER_H);
	GXRect view;
	view.left = body.left;
	view.right = body.right;
	view.top = y;
	view.bottom = body.bottom - footerH;
	s_rectFriends = view;

	// Items
	std::vector<FriendItem> items;
	std::vector<const FriendsEntry *> online, offline;
	for (const FriendsEntry &f : s_friends)
	{
		(f.online ? online : offline).push_back(&f);
	}
	if (!s_requests.empty())
	{
		FriendItem header; header.kind = 0; header.height = GXUIScaleY(SECT_H); items.push_back(header);
		for (const FriendsEntry &r : s_requests)
		{
			FriendItem item; item.kind = 3; item.entry = &r; item.height = GXUIScaleY(REQ_H); items.push_back(item);
		}
	}
	{
		FriendItem header; header.kind = 1; header.height = GXUIScaleY(SECT_H); items.push_back(header);
		if (s_onlineOpen)
		{
			for (const FriendsEntry *f : online)
			{
				FriendItem item; item.kind = 4; item.entry = f; item.height = GXUIScaleY(ROW_H); items.push_back(item);
			}
		}
		FriendItem header2; header2.kind = 2; header2.height = GXUIScaleY(SECT_H); items.push_back(header2);
		if (s_offlineOpen)
		{
			for (const FriendsEntry *f : offline)
			{
				FriendItem item; item.kind = 5; item.entry = f; item.height = GXUIScaleY(ROW_H); items.push_back(item);
			}
		}
	}
	if (s_friends.empty())
	{
		FriendItem hint; hint.kind = 6; hint.height = GXUIScaleY(40); items.push_back(hint);
	}
	Int total = 0;
	for (const FriendItem &item : items) total += item.height;
	s_maxFriends = (std::max)(0, total - view.height());
	s_scrollFriends = (std::max)(0, (std::min)(s_maxFriends, s_scrollFriends));

	Int cy = view.top - s_scrollFriends;
	for (const FriendItem &item : items)
	{
		const Int top = cy;
		const Int bottom = cy + item.height;
		cy = bottom;
		if (top < view.top || bottom > view.bottom)
		{
			continue;
		}
		GXRect row;
		row.left = body.left + pad;
		row.right = body.right - pad;
		row.top = top;
		row.bottom = bottom;
		const Int th = GXUITextHeight(s_textSmall);
		const Int ty = top + (item.height - th) / 2;
		switch (item.kind)
		{
		case 0:
		{
			GXUIDrawText(s_textTiny, GXUIUpper(text("GUI:GOCommunicatorRequests", L"Requests")), row.left, ty, row.right, GXUIColorMuted());
			TheDisplay->drawLine(row.left, bottom - 1, row.right, bottom - 1, 1.0f, GXUIColorLine());
			break;
		}
		case 1:
		case 2:
		{
			const Bool open = item.kind == 1 ? s_onlineOpen : s_offlineOpen;
			UnicodeString label = GXUIUpper(item.kind == 1 ? text("GUI:GOCommunicatorOnline", L"Online") : text("GUI:GOCommunicatorOffline", L"Offline"));
			UnicodeString counted;
			counted.format(L"%s  %d", label.str(), (Int)(item.kind == 1 ? online.size() : offline.size()));
			const Int arrow = (std::max)(6, GXUIScaleX(8));
			const Int arrowH = (std::max)(3, GXUIScaleY(5));
			const Int arrowHR = (std::max)(6, GXUIScaleY(8));
			if (open)
			{
				GXUIDrawArrow(row.left, top + (item.height - arrowH) / 2, arrow, arrowH, GXUIColorMuted());
			}
			else
			{
				GXUIDrawRightArrow(row.left, top + (item.height - arrowHR) / 2, arrowH + 1, arrowHR, GXUIColorMuted());
			}
			GXUIDrawText(s_textTiny, counted, row.left + arrow + GXUIScaleX(6), ty, row.right, GXUIColorMuted());
			TheDisplay->drawLine(row.left, bottom - 1, row.right, bottom - 1, 1.0f, GXUIColorLine());
			addHit(row, HIT_SECTION, -1, item.kind == 1 ? 1 : 2);
			break;
		}
		case 3:
		{
			const UnicodeString name = GXUIFromUtf8(item.entry->display_name);
			GXRect decline = row;
			decline.right = row.right;
			decline.left = decline.right - GXUIScaleX(62);
			decline.top = top + (item.height - GXUIScaleY(BTN_H)) / 2;
			decline.bottom = decline.top + GXUIScaleY(BTN_H);
			GXRect accept = decline;
			accept.right = decline.left - GXUIScaleX(4);
			accept.left = accept.right - GXUIScaleX(58);
			drawName(s_textSmall, name, row.left, ty, accept.left - GXUIScaleX(4), white());
			drawButton(accept, text("GUI:GOUserAccept", L"Accept"), accept.contains(mouse->pos.x, mouse->pos.y));
			drawButton(decline, text("GUI:GODecline", L"Decline"), decline.contains(mouse->pos.x, mouse->pos.y));
			addHit(accept, HIT_ACCEPT, item.entry->user_id);
			addHit(decline, HIT_DECLINE, item.entry->user_id);
			break;
		}
		case 4:
		case 5:
		{
			const Bool on = item.kind == 4;
			if (row.contains(mouse->pos.x, mouse->pos.y))
			{
				TheDisplay->drawFillRect(row.left, row.top, row.width(), row.height(), GameMakeColor(20, 26, 70, 255));
			}
			const Int dot = (std::max)(5, GXUIScaleY(8));
			const Int dotW = (std::max)(5, GXUIScaleX(8));
			GXUIDrawDisc(row.left + GXUIScaleX(4), top + (item.height - dot) / 2, dotW, dot, on ? GameMakeColor(56, 224, 122, 255) : GameMakeColor(110, 116, 140, 255));
			const Int textLeft = row.left + GXUIScaleX(4) + dotW + GXUIScaleX(8);
			const UnicodeString name = GXUIFromUtf8(item.entry->display_name);
			Int used = drawName(s_textSmall, name, textLeft, ty, row.right, on ? white() : GXUIColorMuted());
			if (on && !item.entry->presence.empty())
			{
				const UnicodeString presence = GXUIFromUtf8(item.entry->presence);
				const Int pw = GXUITextWidth(s_textTiny, presence);
				const Int px = row.right - pw - GXUIScaleX(4);
				if (px > textLeft + used + GXUIScaleX(8))
				{
					GXUIDrawText(s_textTiny, presence, px, top + (item.height - GXUITextHeight(s_textTiny)) / 2, row.right, GXUIColorMuted());
				}
			}
			addHit(row, HIT_FRIEND, item.entry->user_id);
			break;
		}
		case 6:
			GXUIDrawWrapped(s_textSmall, text("GUI:GOCommunicatorNoFriends", L"No friends yet. Type a name above to add one."), row.left, top + GXUIScaleY(8), row.width(), GXUIColorMuted(), TRUE);
			break;
		}
	}

	// Footer: "N friends · M online"
	TheDisplay->drawLine(body.left, view.bottom, body.right, view.bottom, 1.0f, GXUIColorLine());
	const UnicodeString format = text("GUI:GOCommunicatorFriendCount", L"%d friends · %d online");
	UnicodeString footer;
	footer.format(format.str(), (Int)s_friends.size(), s_onlineCount);
	GXUIDrawText(s_textTiny, footer, body.left + pad, view.bottom + (footerH - GXUITextHeight(s_textTiny)) / 2, body.right - pad, GXUIColorMuted());
}

// ---------------------------------------------------------------------------------------------------------------------
// Messages tab
// ---------------------------------------------------------------------------------------------------------------------
void drawMessagesTab(const GXRect &body, const MouseIO *mouse)
{
	const Int pad = GXUIScaleX(PAD);
	const Int gap = GXUIScaleY(4);
	GXRect listRect;
	listRect.left = body.left + pad;
	listRect.right = listRect.left + GXUIScaleX(LIST_W);
	listRect.top = body.top + gap;
	listRect.bottom = body.bottom - gap;
	GXRect chatRect;
	chatRect.left = listRect.right + GXUIScaleX(8);
	chatRect.right = body.right - pad;
	chatRect.top = listRect.top;
	chatRect.bottom = listRect.bottom;
	TheDisplay->drawLine(listRect.right + GXUIScaleX(4), listRect.top, listRect.right + GXUIScaleX(4), listRect.bottom, 1.0f, GXUIColorLine());

	// Left: "+ New chat" and the conversations (or the friend picker)
	GXRect newBtn = listRect;
	newBtn.bottom = newBtn.top + GXUIScaleY(BTN_H + 2);
	drawButton(newBtn, s_picker ? text("GUI:GOCommunicatorBack", L"Back") : text("GUI:GOCommunicatorNewChat", L"+ New chat"), newBtn.contains(mouse->pos.x, mouse->pos.y));
	addHit(newBtn, HIT_NEWCHAT);

	GXRect view = listRect;
	view.top = newBtn.bottom + gap;
	s_rectList = view;
	const Int rowH = GXUIScaleY(ROW_H);

	struct Entry { Int kind; int64_t id; Int source; UnicodeString title; Bool online; Bool unread; };
	std::vector<Entry> entries;
	if (s_picker)
	{
		std::vector<const FriendsEntry *> ordered;
		for (const FriendsEntry &f : s_friends) if (f.online) ordered.push_back(&f);
		for (const FriendsEntry &f : s_friends) if (!f.online) ordered.push_back(&f);
		for (const FriendsEntry *f : ordered)
		{
			Entry e; e.kind = HIT_PICK; e.id = f->user_id; e.source = 0; e.title = GXUIFromUtf8(f->display_name); e.online = f->online; e.unread = FALSE;
			entries.push_back(e);
		}
	}
	else
	{
		for (const ConvRow &c : s_convs)
		{
			Entry e; e.kind = HIT_CONV; e.id = c.info.id; e.source = c.source; e.title = c.info.title; e.online = c.info.online; e.unread = c.info.unread;
			entries.push_back(e);
		}
	}
	const Int total = (Int)entries.size() * rowH;
	s_maxList = (std::max)(0, total - view.height());
	s_scrollList = (std::max)(0, (std::min)(s_maxList, s_scrollList));
	if (entries.empty())
	{
		GXUIDrawWrapped(s_textTiny, s_picker ? text("GUI:GOCommunicatorNoFriendsShort", L"No friends to chat with yet.") : text("GUI:GOCommunicatorNoChats", L"No conversations yet. Use + New chat or tap a friend."), view.left + GXUIScaleX(2), view.top + GXUIScaleY(6), view.width() - GXUIScaleX(4), GXUIColorMuted(), TRUE);
	}
	Int cy = view.top - s_scrollList;
	for (const Entry &e : entries)
	{
		const Int top = cy;
		cy += rowH;
		if (top < view.top || top + rowH > view.bottom)
		{
			continue;
		}
		GXRect row = view;
		row.top = top;
		row.bottom = top + rowH;
		const Bool active = !s_picker && e.source == s_activeSource && e.id == s_activeId;
		if (active)
		{
			TheDisplay->drawFillRect(row.left, row.top, row.width(), row.height(), GameMakeColor(30, 40, 110, 255));
		}
		else if (row.contains(mouse->pos.x, mouse->pos.y))
		{
			TheDisplay->drawFillRect(row.left, row.top, row.width(), row.height(), GameMakeColor(20, 26, 70, 255));
		}
		const Int dot = (std::max)(5, GXUIScaleY(8));
		const Int dotW = (std::max)(5, GXUIScaleX(8));
		GXUIDrawDisc(row.left + GXUIScaleX(3), top + (rowH - dot) / 2, dotW, dot, e.online ? GameMakeColor(56, 224, 122, 255) : GameMakeColor(110, 116, 140, 255));
		const Int tx = row.left + GXUIScaleX(3) + dotW + GXUIScaleX(6);
		const Int markRoom = e.unread ? dotW + GXUIScaleX(6) : 0;
		GXUIDrawText(s_textSmall, e.title, tx, top + (rowH - GXUITextHeight(s_textSmall)) / 2, row.right - markRoom, e.unread ? white() : GXUIKitTextColor(FALSE));
		if (e.unread)
		{
			GXUIDrawDisc(row.right - dotW - GXUIScaleX(3), top + (rowH - dot) / 2, dotW, dot, GameMakeColor(214, 40, 57, 255));
		}
		addHit(row, e.kind, e.id, e.source);
	}

	// Right: the conversation
	if (s_activeSource < 0)
	{
		GXUIDrawWrapped(s_textSmall, text("GUI:GOCommunicatorPickChat", L"Select a conversation or start a new chat."), chatRect.left, chatRect.top + GXUIScaleY(10), chatRect.width(), GXUIColorMuted(), TRUE);
		return;
	}
	UnicodeString title;
	for (const ConvRow &c : s_convs)
	{
		if (c.source == s_activeSource && c.info.id == s_activeId)
		{
			title = c.info.title;
		}
	}
	if (title.isEmpty())
	{
		title = GXUIFromUtf8(s_direct.nameOf(s_activeId));
	}
	const Int titleH = GXUIScaleY(22);
	drawName(s_textRegular, title, chatRect.left, chatRect.top + (titleH - GXUITextHeight(s_textRegular)) / 2, chatRect.right, white());
	TheDisplay->drawLine(chatRect.left, chatRect.top + titleH, chatRect.right, chatRect.top + titleH, 1.0f, GXUIColorLine());

	GXRect sendBtn = chatRect;
	sendBtn.bottom = chatRect.bottom;
	sendBtn.top = chatRect.bottom - GXUIScaleY(ENTRY_H);
	sendBtn.left = chatRect.right - GXUIScaleX(56);
	GXRect entryRect = chatRect;
	entryRect.top = sendBtn.top;
	entryRect.right = sendBtn.left - GXUIScaleX(6);
	placeEntry(s_entryChat, entryRect, s_wantChatEntry);
	drawButton(sendBtn, text("GUI:GOCommunicatorSend", L"Send"), sendBtn.contains(mouse->pos.x, mouse->pos.y));
	addHit(sendBtn, HIT_SEND);

	GXRect msgView = chatRect;
	msgView.top = chatRect.top + titleH + gap;
	msgView.bottom = sendBtn.top - gap;
	if (Clock::now() < s_noticeUntil && !s_notice.isEmpty())
	{
		// the notice (e.g. "not friends any more") sits on its own line above the input
		const Int noticeH = GXUITextHeight(s_textTiny) + GXUIScaleY(2);
		GXUIDrawWrapped(s_textTiny, s_notice, msgView.left, msgView.bottom - noticeH, msgView.width(), s_noticeGood ? GameMakeColor(120, 230, 150, 255) : GameMakeColor(255, 130, 120, 255), TRUE);
		msgView.bottom -= noticeH + GXUIScaleY(2);
	}
	s_rectChat = msgView;

	// Lay the lines out: a coloured name above the first line of a run, the body wrapped to the width. The heights are cached
	// (wrapping 80 lines every frame is costly) and recomputed when the lines, the conversation or the width change.
	struct Laid { Int line; Bool header; Int height; };
	static std::vector<Laid> laid;
	static Int s_laidTotal = 0;
	static UnsignedInt s_laidKey = 0;
	static Int s_laidWidth = -1, s_laidSource = -2;
	static int64_t s_laidId = -2;
	const Int nameH = GXUITextHeight(s_textTiny) + GXUIScaleY(1);
	const Int itemGap = GXUIScaleY(3);
	const Int wrapWidth = msgView.width() - GXUIScaleX(4);
	UnsignedInt key = 2166136261u;
	for (const GXConversationLine &line : s_lines)
	{
		key = (key ^ (UnsignedInt)line.text.getLength()) * 16777619u;
		key = (key ^ (UnsignedInt)line.sender.getLength()) * 16777619u;
		key = (key ^ (UnsignedInt)(line.text.getLength() > 0 ? line.text.getCharAt(0) : 0)) * 16777619u;
		key = (key ^ (UnsignedInt)(line.text.getLength() > 1 ? line.text.getCharAt(line.text.getLength() - 1) : 0)) * 16777619u;
	}
	key ^= (UnsignedInt)s_lines.size() << 20;
	if (key != s_laidKey || wrapWidth != s_laidWidth || s_activeSource != s_laidSource || s_activeId != s_laidId || laid.size() != s_lines.size())
	{
		laid.clear();
		s_laidTotal = 0;
		for (size_t i = 0; i < s_lines.size(); ++i)
		{
			Laid l;
			l.line = (Int)i;
			l.header = !s_lines[i].sender.isEmpty() && (i == 0 || s_lines[i - 1].sender.compareNoCase(s_lines[i].sender) != 0);
			l.height = GXUIDrawWrapped(s_textBody, s_lines[i].text, 0, 0, wrapWidth, white(), FALSE) + itemGap + (l.header ? nameH : 0);
			s_laidTotal += l.height;
			laid.push_back(l);
		}
		s_laidKey = key;
		s_laidWidth = wrapWidth;
		s_laidSource = s_activeSource;
		s_laidId = s_activeId;
	}
	const Int totalH = s_laidTotal;
	if (laid.empty())
	{
		GXUIDrawWrapped(s_textTiny, text("GUI:GOCommunicatorEmptyChat", L"This chat is empty. Send a message to start the conversation."), msgView.left, msgView.top + GXUIScaleY(4), msgView.width(), GXUIColorMuted(), TRUE);
	}
	s_maxChat = (std::max)(0, totalH - msgView.height());
	s_scrollChat = (std::max)(0, (std::min)(s_maxChat, s_scrollChat));
	Int by = msgView.bottom + s_scrollChat;
	for (size_t i = laid.size(); i-- > 0;)
	{
		const Laid &l = laid[i];
		const Int top = by - l.height;
		by = top;
		if (top < msgView.top || top + l.height > msgView.bottom)
		{
			continue;
		}
		const GXConversationLine &line = s_lines[l.line];
		Int y = top;
		if (l.header)
		{
			GXUIDrawText(s_textTiny, line.sender, msgView.left, y, msgView.right, line.mine ? GameMakeColor(186, 255, 12, 255) : GXUINameColor(line.sender));
			y += nameH;
		}
		GXUIDrawWrapped(s_textBody, line.text, msgView.left, y, msgView.width() - GXUIScaleX(4), line.sender.isEmpty() ? GXUIColorMuted() : white(), TRUE);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The popup
// ---------------------------------------------------------------------------------------------------------------------
void drawMenu(const MouseIO *mouse)
{
	if (!s_menuOpen)
	{
		return;
	}
	NGMP_OnlineServices_SocialInterface *s = social();
	const Bool ignored = s != nullptr && s->IsUserIgnored(s_menuId);
	struct Item { Int action; UnicodeString label; };
	const Item items[4] = {
		{ MENU_MESSAGE, text("GUI:GOMessage", L"Message") },
		{ MENU_PROFILE, text("GUI:GOProfile", L"View profile") },
		{ MENU_REMOVE, text("GUI:GORemoveFriend", L"Remove") },
		{ MENU_IGNORE, ignored ? text("GUI:Unignore", L"Unignore") : text("GUI:GOIgnore", L"Ignore") },
	};
	const Int w = GXUIScaleX(MENU_W);
	const Int rowH = GXUIScaleY(MENU_ROW);
	const Int h = 4 * rowH + GXUIScaleY(4);
	Int left = s_menuAnchor.right - w - GXUIScaleX(4);
	left = (std::max)(s_popRect.left + 2, left);
	Int top = s_menuAnchor.bottom - GXUIScaleY(2);
	if (top + h > s_popRect.bottom)
	{
		top = (std::max)(s_popRect.top, s_menuAnchor.top - h + GXUIScaleY(2));
	}
	TheDisplay->drawFillRect(left, top, w, h, GameMakeColor(8, 10, 28, 255));
	GXUIDrawFrame(GXUIColorLine(), left, top, w, h);
	s_menuHits.clear();
	for (Int i = 0; i < 4; ++i)
	{
		GXRect r;
		r.left = left + GXUIScaleX(2);
		r.right = left + w - GXUIScaleX(2);
		r.top = top + GXUIScaleY(2) + i * rowH;
		r.bottom = r.top + rowH;
		const Bool hot = r.contains(mouse->pos.x, mouse->pos.y);
		if (hot)
		{
			TheDisplay->drawFillRect(r.left, r.top, r.width(), r.height(), GameMakeColor(30, 40, 110, 255));
		}
		GXUIDrawText(s_textSmall, items[i].label, r.left + GXUIScaleX(6), r.top + (rowH - GXUITextHeight(s_textSmall)) / 2, r.right, GXUIKitTextColor(hot));
		Hit hit;
		hit.r = r;
		hit.arg = items[i].action;
		s_menuHits.push_back(hit);
	}
}

void drawPopup(GameWindow *window, WinInstanceData *)
{
	if (s_textTitle == nullptr || s_textRegular == nullptr || s_textSmall == nullptr || s_textTiny == nullptr || s_textBody == nullptr)
	{
		return;
	}
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	const MouseIO *mouse = TheMouse->getMouseStatus();
	const Clock::time_point now = Clock::now();
	if (now >= s_nextRefetch && social() != nullptr)
	{
		social()->GetFriendsList(false, nullptr);
		s_nextRefetch = now + std::chrono::milliseconds(REFETCH_MS);
	}
	if (now >= s_nextRefresh)
	{
		refreshData();
		s_nextRefresh = now + std::chrono::milliseconds(REFRESH_MS);
	}

	const Int displayW = (Int)TheDisplay->getWidth();
	const Int displayH = (Int)TheDisplay->getHeight();
	// GeneralsX @tweak Flux Build 05/12/2026 v1.5 centred on the screen with lengths (it is top-level: it does not follow a layout's transform)
	const Int width = (std::min)(GXUIScaleX(s_tab == TAB_MESSAGES ? POP_W_MESSAGES : POP_W_FRIENDS), displayW - GXUIScaleX(8));
	const Int height = (std::min)(GXUIScaleY(POP_H), displayH - GXUIScaleY(8));
	s_popRect.left = (displayW - width) / 2;
	s_popRect.right = s_popRect.left + width;
	s_popRect.top = (displayH - height) / 2;
	s_popRect.bottom = s_popRect.top + height;
	window->winSetPosition(s_popRect.left, s_popRect.top);
	window->winSetSize(s_popRect.width(), s_popRect.height());

	s_hits.clear();
	s_wantChatEntry = FALSE;
	s_wantAddEntry = FALSE;
	s_rectFriends = s_rectList = s_rectChat = GXRect();

	TheDisplay->drawFillRect(s_popRect.left, s_popRect.top, s_popRect.width(), s_popRect.height(), GXUIColorPanelFill());
	GXUIDrawFrame(GXUIColorLine(), s_popRect.left, s_popRect.top, s_popRect.width(), s_popRect.height());

	const Int pad = GXUIScaleX(PAD);
	// Title "<name>#tag" and the close X
	const Int headerH = GXUIScaleY(HEADER_H);
	const UnicodeString name(auth != nullptr ? auth->GetDisplayNameW().c_str() : L"");
	drawName(s_textTitle, name, s_popRect.left + pad, s_popRect.top + (headerH - GXUITextHeight(s_textTitle)) / 2, s_popRect.right - GXUIScaleX(CLOSE_SIZE) - 2 * pad, white());
	GXRect close;
	close.right = s_popRect.right - pad;
	close.left = close.right - GXUIScaleX(CLOSE_SIZE);
	close.top = s_popRect.top + (headerH - GXUIScaleY(CLOSE_SIZE)) / 2;
	close.bottom = close.top + GXUIScaleY(CLOSE_SIZE);
	const Bool closeHot = close.contains(mouse->pos.x, mouse->pos.y);
	GXUIDrawCross(close.left + GXUIScaleX(5), close.top + GXUIScaleY(5), close.width() - GXUIScaleX(10), close.height() - GXUIScaleY(10), GXUIKitTextColor(closeHot));
	addHit(close, HIT_CLOSE);
	TheDisplay->drawLine(s_popRect.left, s_popRect.top + headerH, s_popRect.right, s_popRect.top + headerH, 1.0f, GXUIColorLine());

	// Tabs: Messages | Friends
	const Int tabsH = GXUIScaleY(TABS_H);
	const Int tabsTop = s_popRect.top + headerH;
	const Int tabW = s_popRect.width() / 2;
	bool anyUnread = false;
	for (const ConvRow &c : s_convs) if (c.info.unread) anyUnread = true;
	for (Int i = 0; i < 2; ++i)
	{
		GXRect r;
		r.left = s_popRect.left + i * tabW;
		r.right = i == 0 ? r.left + tabW : s_popRect.right;
		r.top = tabsTop;
		r.bottom = tabsTop + tabsH;
		const Int which = i == 0 ? TAB_MESSAGES : TAB_FRIENDS;
		const Bool active = s_tab == which;
		TheDisplay->drawFillRect(r.left, r.top, r.width(), r.height(), active ? GameMakeColor(30, 40, 110, 255) : GameMakeColor(12, 15, 40, 255));
		UnicodeString label = GXUIUpper(i == 0 ? text("GUI:GOCommunicatorMessages", L"Messages") : text("GUI:GOCommunicatorFriends", L"Friends"));
		const Int tw = GXUITextWidth(s_textSmall, label);
		const Int tx = r.left + (r.width() - tw) / 2;
		GXUIDrawText(s_textSmall, label, tx, r.top + (r.height() - GXUITextHeight(s_textSmall)) / 2, r.right, active ? white() : GXUIColorMuted());
		if (i == 0 && anyUnread)
		{
			const Int dot = (std::max)(5, GXUIScaleY(8));
			GXUIDrawDisc(tx + tw + GXUIScaleX(5), r.top + (r.height() - dot) / 2, (std::max)(5, GXUIScaleX(8)), dot, GameMakeColor(214, 40, 57, 255));
		}
		if (active)
		{
			TheDisplay->drawFillRect(r.left, r.bottom - GXUIScaleY(2), r.width(), (std::max)(1, GXUIScaleY(2)), GXUIKitTextColor(TRUE));
		}
		addHit(r, HIT_TAB, -1, which);
	}
	GXRect body;
	body.left = s_popRect.left;
	body.right = s_popRect.right;
	body.top = tabsTop + tabsH;
	body.bottom = s_popRect.bottom;
	if (s_tab == TAB_FRIENDS)
	{
		drawFriendsTab(body, mouse);
	}
	else
	{
		drawMessagesTab(body, mouse);
	}
	if (s_entryChat != nullptr)
	{
		s_entryChat->winHide(!s_wantChatEntry);
	}
	if (s_entryAdd != nullptr)
	{
		s_entryAdd->winHide(!s_wantAddEntry);
	}
	drawMenu(mouse);
}

WindowMsgHandledType inputPopup(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	{
		s_downX = s_lastY = 0;
		s_downX = (Short)LOLONGTOSHORT(mData1);
		s_downY = (Short)HILONGTOSHORT(mData1);
		s_lastY = s_downY;
		s_pressed = TRUE;
		s_dragged = FALSE;
		for (const Hit &hit : s_hits)
		{
			if (hit.r.contains(s_downX, s_downY))
			{
				GXUIPlayKitClick();
				break;
			}
		}
		return MSG_HANDLED;
	}
	case GWM_LEFT_DRAG:
	case GWM_MOUSE_POS:
	{
		if (!s_pressed)
		{
			return MSG_HANDLED;
		}
		const Int y = (Short)HILONGTOSHORT(mData1);
		const Int x = (Short)LOLONGTOSHORT(mData1);
		if (!s_dragged && abs(y - s_downY) > GXUIScaleY(6))
		{
			s_dragged = TRUE;
		}
		if (s_dragged)
		{
			scrollAt(s_downX, s_downY, s_lastY - y, FALSE);
			(void)x;
		}
		s_lastY = y;
		return MSG_HANDLED;
	}
	case GWM_LEFT_UP:
	{
		const Int x = (Short)LOLONGTOSHORT(mData1);
		const Int y = (Short)HILONGTOSHORT(mData1);
		const Bool wasDragged = s_dragged;
		s_pressed = FALSE;
		s_dragged = FALSE;
		if (!wasDragged)
		{
			onTap(x, y);
		}
		return MSG_HANDLED;
	}
	case GWM_WHEEL_UP:
	case GWM_WHEEL_DOWN:
	{
		const MouseIO *mouse = TheMouse->getMouseStatus();
		scrollAt(mouse->pos.x, mouse->pos.y, (msg == GWM_WHEEL_UP ? -1 : 1) * GXUIScaleY(ROW_H) * 2, TRUE);
		return MSG_HANDLED;
	}
	}
	return MSG_IGNORED;
}

WindowMsgHandledType systemPopup(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	if (msg == GEM_EDIT_DONE)
	{
		GameWindow *from = (GameWindow *)mData1;
		if (from != nullptr && from == s_entryChat)
		{
			submitChat();
		}
		else if (from != nullptr && from == s_entryAdd)
		{
			submitAdd();
		}
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

// A full screen window under the popup: a tap anywhere else closes it.
WindowMsgHandledType inputCatcher(GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2)
{
	switch (msg)
	{
	case GWM_LEFT_DOWN:
	case GWM_RIGHT_DOWN:
		return MSG_HANDLED;
	case GWM_LEFT_UP:
	case GWM_RIGHT_UP:
		GXCommunicatorClose();
		return MSG_HANDLED;
	}
	return MSG_IGNORED;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------------------------------------------------
void GXCommunicatorAddSource(GXConversationSource *source)
{
	if (source != nullptr && std::find(s_sources.begin(), s_sources.end(), source) == s_sources.end())
	{
		if (s_sources.empty())
		{
			s_sources.push_back(&s_direct);
		}
		s_sources.push_back(source);
	}
}

void GXCommunicatorRemoveSource(GXConversationSource *source)
{
	for (size_t i = 1; i < s_sources.size(); ++i)
	{
		if (s_sources[i] == source)
		{
			s_sources.erase(s_sources.begin() + i);
			return;
		}
	}
}

bool GXCommunicatorIsOpen()
{
	return s_popup != nullptr;
}

void GXCommunicatorOpen(int rightUnits, int topUnits, Bool messagesTab, int64_t openWithUser)
{
	(void)rightUnits; (void)topUnits;
	if (s_popup != nullptr || TheWindowManager == nullptr || TheDisplay == nullptr)
	{
		return;
	}
	if (s_sources.empty())
	{
		s_sources.push_back(&s_direct);
	}
	s_rightUnits = rightUnits; // kept for the API; the popup is centred on screen
	s_topUnits = topUnits;
	s_picker = FALSE;
	s_menuOpen = FALSE;
	s_scrollFriends = s_scrollList = s_scrollChat = 0;
	s_activeSource = -1;
	s_activeId = -1;
	s_notice = UnicodeString::TheEmptyString;
	s_pressed = s_dragged = FALSE;

	GXUIFreeString(s_textTitle);
	GXUIFreeString(s_textRegular);
	GXUIFreeString(s_textSmall);
	GXUIFreeString(s_textTiny);
	GXUIFreeString(s_textBody);
	s_textTitle = GXUINewString(13, TRUE);
	s_textRegular = GXUINewString(12, TRUE);
	s_textSmall = GXUINewString(11, TRUE);
	s_textTiny = GXUINewString(9, FALSE);
	s_textBody = GXUINewString(11, FALSE);

	// Chat that arrived while the popup was closed shows as unread; opening it takes over the notification count, like the
	// buddy overlay does. While it is open the service stops counting new messages (m_bOverlayActive).
	NGMP_OnlineServices_SocialInterface *s = social();
	if (s != nullptr)
	{
		s_direct.snapshotUnread();
		s->RegisterForRealtimeServiceUpdates();
		s->ClearGlobalNotificatations();
		s->GetFriendsList(false, nullptr);
		s->GetBlockList(nullptr);
	}
	s_nextRefetch = Clock::now() + std::chrono::milliseconds(REFETCH_MS);
	s_nextRefresh = Clock::time_point();
	refreshData();
	bool anyUnread = false;
	for (const ConvRow &c : s_convs) if (c.info.unread) anyUnread = true;
	s_tab = (messagesTab || anyUnread || openWithUser >= 0) ? TAB_MESSAGES : TAB_FRIENDS;
	if (openWithUser >= 0)
	{
		s_direct.startWithUser(openWithUser);
		openConversation(0, openWithUser);
	}

	GameWindow *parent = nullptr; // top-level: drawn above every screen window and not hit by their taps
	s_catcher = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(), nullptr, nullptr);
	s_popup = TheWindowManager->winCreate(parent, WIN_STATUS_ENABLED | WIN_STATUS_NO_FOCUS, 0, 0, GXUIScaleX(POP_W_FRIENDS), GXUIScaleY(POP_H), systemPopup, nullptr);
	if (s_catcher != nullptr)
	{
		s_catcher->winSetInputFunc(inputCatcher);
	}
	if (s_popup == nullptr)
	{
		closeAll();
		leaveRealtime();
		return;
	}
	s_popup->winSetInputFunc(inputPopup);
	s_popup->winSetDrawFunc(drawPopup);
	s_entryChat = makeEntry(s_popup);
	s_entryAdd = makeEntry(s_popup);
}

void GXCommunicatorToggle(int rightUnits, int topUnits)
{
	if (s_popup != nullptr)
	{
		GXCommunicatorClose();
	}
	else
	{
		GXCommunicatorOpen(rightUnits, topUnits, FALSE, -1);
	}
}

void GXCommunicatorClose()
{
	const Bool wasOpen = s_popup != nullptr;
	closeAll();
	if (wasOpen)
	{
		leaveRealtime();
	}
}

void GXCommunicatorShutdown()
{
	const Bool wasOpen = s_popup != nullptr;
	closeAll();
	if (wasOpen)
	{
		leaveRealtime();
	}
	GXUIFreeString(s_textTitle);
	GXUIFreeString(s_textRegular);
	GXUIFreeString(s_textSmall);
	GXUIFreeString(s_textTiny);
	GXUIFreeString(s_textBody);
}

bool GXCommunicatorAddFriendByName(const UnicodeString &input, UnicodeString &resultText)
{
	NGMP_OnlineServices_SocialInterface *s = social();
	NGMP_OnlineServices_AuthInterface *auth = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_AuthInterface>();
	if (s == nullptr || auth == nullptr)
	{
		resultText = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicatorNotOnline", L"You are not online.");
		return false;
	}
	const std::string wanted = lowerAscii(to_utf8(std::wstring(input.str())));
	const bool hasTag = wanted.find('#') != std::string::npos;
	auto strip = [](const std::string &name) { const size_t h = name.find('#'); return h == std::string::npos ? name : name.substr(0, h); };
	std::map<int64_t, std::string> candidates;
	for (auto &kv : s->GetRecentlyPlayedWithList())
	{
		candidates[kv.first] = kv.second.display_name;
	}
	if (NGMP_OnlineServices_RoomsInterface *rooms = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_RoomsInterface>())
	{
		for (auto &kv : rooms->GetMembersListForCurrentRoom())
		{
			candidates[(int64_t)kv.first] = kv.second.display_name;
		}
	}
	if (NGMP_OnlineServices_LobbyInterface *lobby = NGMP_OnlineServicesManager::GetInterface<NGMP_OnlineServices_LobbyInterface>())
	{
		for (auto &member : lobby->GetMembersListForCurrentRoom())
		{
			candidates[member.user_id] = member.display_name;
		}
	}
	for (auto &kv : candidates)
	{
		const std::string name = lowerAscii(kv.second);
		const bool match = hasTag ? name == wanted : (name == wanted || strip(name) == wanted);
		if (!match)
		{
			continue;
		}
		if (kv.first == auth->GetUserID())
		{
			resultText = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicatorThatIsYou", L"That is you.");
			return false;
		}
		if (s->IsUserFriend(kv.first))
		{
			resultText = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicatorAlreadyFriend", L"Already your friend.");
			return false;
		}
		if (s->IsUserPendingRequest(kv.first))
		{
			// they asked first: accepting is what the player means
			s->AcceptPendingRequest(kv.first);
		}
		else
		{
			s->AddFriend(kv.first);
		}
		scheduleRefetch(900);
		UnicodeString sent;
		sent.format(TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicatorRequestSent", L"Friend request sent to %s.").str(), GXUIFromUtf8(kv.second).str());
		resultText = sent;
		return true;
	}
	resultText = TheGameText->FETCH_OR_SUBSTITUTE("GUI:GOCommunicatorNotFound", L"Could not find that player. Players you met in a lobby, room or recent game can be added by name.");
	return false;
}
