/*
 * This file is part of the TrinityCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "ChatPackets.h"
#include "Common.h"
#include "Player.h"
#include "RBAC.h"
#include "WorldSession.h"

namespace
{
    // The client's own GM chat icon (same texture it uses for the normal GM tag)
    char const* const GM_BADGE = "|TInterface\\ChatFrame\\UI-ChatIcon-Blizz.blp:12:20:0:0:32:16:4:28:0:16|t ";

    // Returns the colour prefix for an account level, or nullptr for no colour
    char const* GetAccountColor(uint32 security)
    {
        switch (security)
        {
            case SEC_DONOR:         // 1 - Donor
            case SEC_GMPLAYER:      // 2 - GM Player Account (same as Donor)
                return "|cffa335ee"; // Epic Purple
            case SEC_MODERATOR:     // 3 - Chat Moderator
                return "|cff00ccff"; // Blizzard GM / Heirloom Blue
            case SEC_TRIALGM:       // 4 - Trial GM
                return "|cff00ff96"; // Jade Green
            case SEC_PROMOSTAFF:    // 5 - Promo / Event Staff
                return "|cffff69b4"; // Event Pink
            case SEC_GAMEMASTER:    // 6 - Full GM
                return "|cff1eff00"; // Uncommon Green
            case SEC_LEGACYSTAFF:   // 7 - Legacy Staff
                return "|cffe6cc80"; // Artifact Tan
            case SEC_DEVELOPER:     // 8 - Developer
                return "|cffff8000"; // Legendary Orange
            case SEC_ADMINISTRATOR: // 9 - Administrator
                return "|cffff2020"; // Bright Red
            case SEC_OWNER:         // 10 - Owner
                return "|cffffd100"; // System Gold
            case SEC_CONSOLE:       // 11 - Console
                return "|cff5865f2"; // Discord Purple (Blurple)
            case SEC_PLAYER:        // 0 - Regular Player
            default:
                return nullptr;
        }
    }
}

void WorldPackets::Chat::ChatMessage::Read()
{
    SlashCmd = static_cast<ChatMsg>(_worldPacket.read<int32>());
    Language = static_cast<::Language>(_worldPacket.read<int32>());

    switch (SlashCmd)
    {
        case CHAT_MSG_SAY:
        case CHAT_MSG_EMOTE:
        case CHAT_MSG_YELL:
        case CHAT_MSG_PARTY:
        case CHAT_MSG_PARTY_LEADER:
        case CHAT_MSG_GUILD:
        case CHAT_MSG_OFFICER:
        case CHAT_MSG_RAID:
        case CHAT_MSG_RAID_LEADER:
        case CHAT_MSG_RAID_WARNING:
        case CHAT_MSG_BATTLEGROUND:
        case CHAT_MSG_BATTLEGROUND_LEADER:
        case CHAT_MSG_AFK:
        case CHAT_MSG_DND:
            Text = _worldPacket.ReadCString(Language != LANG_ADDON);
            break;
        case CHAT_MSG_WHISPER:
        case CHAT_MSG_CHANNEL:
            _worldPacket >> Target;
            Text = _worldPacket.ReadCString(Language != LANG_ADDON);
            break;
        default:
            break;
    }
}

WorldPackets::Chat::Chat::Chat(Chat const& chat) : ServerPacket(chat.GetOpcode(), chat._worldPacket.size()),
    SlashCmd(chat.SlashCmd), _Language(chat._Language), SenderGUID(chat.SenderGUID), TargetGUID(chat.TargetGUID),
    SenderName(chat.SenderName), TargetName(chat.TargetName),
    _Channel(chat._Channel), ChatText(chat.ChatText), AchievementID(chat.AchievementID), ChatTag(chat.ChatTag)
{
}

void WorldPackets::Chat::Chat::Initialize(ChatMsg chatType, Language language, WorldObject const* sender, WorldObject const* receiver, std::string_view message,
    uint32 achievementId /*= 0*/, std::string_view channelName /*= ""*/, LocaleConstant locale /*= DEFAULT_LOCALE*/, std::string_view addonPrefix /*= ""*/)
{
    // Clear everything because same packet can be used multiple times
    Clear();
    _worldPacket.SetOpcode(SMSG_MESSAGECHAT);

    SenderGUID.Clear();
    TargetGUID.Clear();
    SenderName.clear();
    TargetName.clear();
    ChatTag = CHAT_TAG_NONE;

    SlashCmd = chatType;
    _Language = language;

    if (sender)
        SetSender(sender, locale);

    if (receiver)
        SetReceiver(receiver, locale);

    AchievementID = achievementId;
    _Channel = channelName;
    ChatText = message;
    if (!addonPrefix.empty())
    {
        // addon prefix is not really a separate thing in 3.3.5
        // it can be either passed as part of the message directly (from client packet)
        // or separately in addonPrefix argument (server initiated send) to minimize API difference between 3.3.5 and master branch
        ChatText.insert(0, 1, '\t').insert(0, addonPrefix);
    }

    // ---------------------------------------------------------------------
    // Custom rank name colouring
    //
    // The client uses the sender name both as hyperlink data and as display
    // text, so colour codes cannot go in SenderName. Instead, for ranked
    // players we build the whole chat line ourselves (with the colour outside
    // the link data) and send it as a system message the client prints as-is.
    // Because the client no longer sees a real chat message from the player,
    // the <GM> badge (and channel number) have to be built into the line too.
    // ---------------------------------------------------------------------
    if (sender && _Language != LANG_ADDON)
    {
        if (Player const* playerSender = sender->ToPlayer())
        {
            WorldSession* session = playerSender->GetSession(); // HasPermission() is non-const

            if (char const* color = GetAccountColor(session->GetSecurity()))
            {
                char const* prefix = "";
                char const* verb = ": ";
                char const* textColor = "|cffffffff";
                bool isChannel = false;
                bool monsterType = false; // send as creature speech: real name colouring + bubble
                bool supported = true;

                switch (chatType)
                {
                    case CHAT_MSG_SAY:
                        monsterType = true;
                        textColor = "|cffffffff";
                        break;
                    case CHAT_MSG_YELL:
                        monsterType = true;
                        textColor = "|cffff4040";
                        break;
                    case CHAT_MSG_WHISPER:  // incoming whisper only (WHISPER_INFORM is left alone)
                        verb = " whispers: ";
                        textColor = "|cffff80ff";
                        break;
                    case CHAT_MSG_PARTY:
                        prefix = "[Party] ";
                        textColor = "|cffaaaaff";
                        break;
                    case CHAT_MSG_PARTY_LEADER:
                        prefix = "[Party Leader] ";
                        textColor = "|cffaaaaff";
                        break;
                    case CHAT_MSG_GUILD:
                        prefix = "[Guild] ";
                        textColor = "|cff40ff40";
                        break;
                    case CHAT_MSG_OFFICER:
                        prefix = "[Officer] ";
                        textColor = "|cff40c040";
                        break;
                    case CHAT_MSG_RAID:
                        prefix = "[Raid] ";
                        textColor = "|cffff7f00";
                        break;
                    case CHAT_MSG_RAID_LEADER:
                        prefix = "[Raid Leader] ";
                        textColor = "|cffff7f00";
                        break;
                    case CHAT_MSG_CHANNEL:
                        isChannel = true;
                        textColor = "|cffffc0c0";
                        supported = !_Channel.empty();
                        break;
                    default:
                        supported = false; // everything else is left untouched
                        break;
                }

                if (supported)
                {
                    std::string name = SenderName;
                    std::string originalText(ChatText);

                    // GM badge: only while the player's GM chat tag is switched on (.gm chat on/off)
                    bool showBadge = (ChatTag & CHAT_TAG_GM) != 0;

                    // Say / Yell: send as creature speech from the player's own GUID.
                    // The client prints the name as plain text (no hyperlink), so colour codes are
                    // valid, and keeping the GUID lets the chat bubble attach to the player.
                    if (monsterType)
                    {
                        SenderName = std::string(showBadge ? GM_BADGE : "") + color + "[" + name + "]|r";
                        ChatText = textColor + originalText + "|r";
                        SlashCmd = (chatType == CHAT_MSG_SAY) ? CHAT_MSG_MONSTER_SAY : CHAT_MSG_MONSTER_YELL;
                        _Language = LANG_UNIVERSAL;
                        ChatTag = CHAT_TAG_NONE;
                        _Channel.clear();
                        _worldPacket.SetOpcode(SMSG_MESSAGECHAT);
                        return;
                    }

                    std::string line = textColor;

                    // Channel header, e.g. [General] (the client's channel number is not known server-side)
                    if (isChannel)
                        line += "|Hchannel:" + _Channel + "|h[" + _Channel + "]|h ";

                    line += prefix;

                    if (showBadge)
                        line += GM_BADGE;

                    // Colour sits OUTSIDE the link data: |Hplayer:Name|h|cffCOLOR[Name]|r|h
                    line += "|Hplayer:" + name + "|h" + color + "[" + name + "]|r|h";
                    line += textColor;
                    line += verb;
                    line += originalText;
                    line += "|r";

                    ChatText = line;

                    // Send as a plain system message so the client prints it unmodified
                    SlashCmd = CHAT_MSG_SYSTEM;
                    SenderGUID.Clear();
                    SenderName.clear();
                    ChatTag = CHAT_TAG_NONE;
                    _Channel.clear();
                    _worldPacket.SetOpcode(SMSG_MESSAGECHAT);
                }
            }
        }
    }
}

void WorldPackets::Chat::Chat::SetSender(WorldObject const* sender, LocaleConstant locale)
{
    SenderGUID = sender->GetGUID();
    SenderName = sender->GetNameForLocaleIdx(locale);

    if (Player const* playerSender = sender->ToPlayer())
    {
        ChatTag = playerSender->GetChatTag();

        WorldSession* session = playerSender->GetSession(); // HasPermission() is non-const

        // Addon traffic must stay on the normal opcode or addons may break
        if (_Language != LANG_ADDON && session->HasPermission(rbac::RBAC_PERM_COMMAND_GM_CHAT))
            _worldPacket.SetOpcode(SMSG_GM_MESSAGECHAT);
    }
}

void WorldPackets::Chat::Chat::SetReceiver(WorldObject const* receiver, LocaleConstant locale)
{
    TargetGUID = receiver->GetGUID();
    TargetName = receiver->GetNameForLocaleIdx(locale);
}

WorldPacket const* WorldPackets::Chat::Chat::Write()
{
    _worldPacket << uint8(SlashCmd);
    _worldPacket << int32(_Language);
    _worldPacket << SenderGUID;
    _worldPacket << uint32(0);  // some flags
    switch (SlashCmd)
    {
        case CHAT_MSG_MONSTER_SAY:
        case CHAT_MSG_MONSTER_PARTY:
        case CHAT_MSG_MONSTER_YELL:
        case CHAT_MSG_MONSTER_WHISPER:
        case CHAT_MSG_MONSTER_EMOTE:
        case CHAT_MSG_RAID_BOSS_EMOTE:
        case CHAT_MSG_RAID_BOSS_WHISPER:
        case CHAT_MSG_BATTLENET:
            _worldPacket << uint32(SenderName.length() + 1);
            _worldPacket << SenderName;
            TargetGUIDPos = _worldPacket.wpos();
            _worldPacket << TargetGUID;
            if (!TargetGUID.IsEmpty() && !TargetGUID.IsPlayer() && !TargetGUID.IsPet())
            {
                _worldPacket << uint32(TargetName.length() + 1);
                _worldPacket << TargetName;
            }
            break;
        case CHAT_MSG_WHISPER_FOREIGN:
            _worldPacket << uint32(SenderName.length() + 1);
            _worldPacket << SenderName;
            TargetGUIDPos = _worldPacket.wpos();
            _worldPacket << TargetGUID;
            break;
        case CHAT_MSG_BG_SYSTEM_NEUTRAL:
        case CHAT_MSG_BG_SYSTEM_ALLIANCE:
        case CHAT_MSG_BG_SYSTEM_HORDE:
            TargetGUIDPos = _worldPacket.wpos();
            _worldPacket << TargetGUID;
            if (!TargetGUID.IsEmpty() && !TargetGUID.IsPlayer())
            {
                _worldPacket << uint32(TargetName.length() + 1);
                _worldPacket << TargetName;
            }
            break;
        case CHAT_MSG_ACHIEVEMENT:
        case CHAT_MSG_GUILD_ACHIEVEMENT:
            TargetGUIDPos = _worldPacket.wpos();
            _worldPacket << TargetGUID;
            break;
        default:
            if (GetOpcode() == SMSG_GM_MESSAGECHAT)
            {
                _worldPacket << uint32(SenderName.length() + 1);
                _worldPacket << SenderName;
            }

            if (SlashCmd == CHAT_MSG_CHANNEL)
            {
                ASSERT(!_Channel.empty());
                _worldPacket << _Channel;
            }

            TargetGUIDPos = _worldPacket.wpos();
            _worldPacket << TargetGUID;
            break;
    }

    _worldPacket << uint32(ChatText.length() + 1);
    _worldPacket << ChatText;
    _worldPacket << uint8(ChatTag);

    if (SlashCmd == CHAT_MSG_ACHIEVEMENT || SlashCmd == CHAT_MSG_GUILD_ACHIEVEMENT)
        _worldPacket << uint32(AchievementID);

    return &_worldPacket;
}

WorldPacket const* WorldPackets::Chat::Emote::Write()
{
    _worldPacket << EmoteID;
    _worldPacket << Guid;

    return &_worldPacket;
}

void WorldPackets::Chat::EmoteClient::Read()
{
    _worldPacket >> EmoteID;
}

WorldPacket const* WorldPackets::Chat::ChatServerMessage::Write()
{
    _worldPacket << int32(MessageID);
    _worldPacket << StringParam;

    return &_worldPacket;
}

void WorldPackets::Chat::CTextEmote::Read()
{
    _worldPacket >> EmoteID;
    _worldPacket >> SoundIndex;
    _worldPacket >> Target;
}

WorldPacket const* WorldPackets::Chat::STextEmote::Write()
{
    _worldPacket << SourceGUID;
    _worldPacket << int32(EmoteID);
    _worldPacket << int32(SoundIndex);
    _worldPacket << uint32(TargetName.size() + 1 /*size in bytes, not string length*/);
    _worldPacket << TargetName;

    return &_worldPacket;
}

WorldPacket const* WorldPackets::Chat::PrintNotification::Write()
{
    _worldPacket << NotifyText;

    return &_worldPacket;
}