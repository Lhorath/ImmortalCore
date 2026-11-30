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

#ifndef TRINITYCORE_COMMON_H
#define TRINITYCORE_COMMON_H

#include "Define.h"
#include <array>
#include <string>

#define STRINGIZE(a) #a

enum TimeConstants
{
    MINUTE          = 60,
    HOUR            = MINUTE*60,
    DAY             = HOUR*24,
    WEEK            = DAY*7,
    MONTH           = DAY*30,
    YEAR            = DAY*365,
    IN_MILLISECONDS = 1000
};

enum AccountTypes
{
    SEC_PLAYER          = 0,            // Regular Player Accounts.
    SEC_DONOR           = 1,            // Purely Cosmetic, Same Commands as Player, but has custom chat color.
    SEC_GMPLAYER        = 2,            // GM's Player Accounts, Only To See Tickets Come In, But Not Interact with tickets. Same Chat color as donor
    SEC_MODERATOR       = 3,            // Chat Moderator, Can have some commands, Can do tickets, no add items or send mail.
    SEC_TRIALGM         = 4,            // Trial GM, Can have some commands, Can do tickets, some restrictions
    SEC_PROMOSTAFF      = 5,            // Event Staff, Runs Custom Events / MARKETTING ETC
    SEC_GAMEMASTER      = 6,            // Full GM, Can do everything.
    SEC_LEGACYSTAFF     = 7,            // Full GM Powers, Can Do Everything. Retired/Inactive Staff No Longer Active, but still has powers to do everything.
    SEC_DEVELOPER       = 8,            // Full administrative powers.
    SEC_ADMINISTRATOR   = 9,            // Full administrative powers. Can Add/Remove Staff.
    SEC_OWNER           = 10,           // Full administrative powers. Server Owner.
    SEC_CONSOLE         = 11            // must be always last in list, accounts must have less security level always also
};

enum LocaleConstant : uint8
{
    LOCALE_enUS = 0,
    LOCALE_koKR = 1,
    LOCALE_frFR = 2,
    LOCALE_deDE = 3,
    LOCALE_zhCN = 4,
    LOCALE_zhTW = 5,
    LOCALE_esES = 6,
    LOCALE_esMX = 7,
    LOCALE_ruRU = 8,

    TOTAL_LOCALES
};

#define DEFAULT_LOCALE LOCALE_enUS

#define MAX_LOCALES 8

TC_COMMON_API extern char const* localeNames[TOTAL_LOCALES];

TC_COMMON_API LocaleConstant GetLocaleByName(std::string const& name);

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_PI_4
#define M_PI_4 0.785398163397448309616
#endif

#define MAX_QUERY_LEN 32*1024

#endif
