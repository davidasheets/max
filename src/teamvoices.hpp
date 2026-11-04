/* Copyright (c) 2026 M.A.X. Port Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef TEAMVOICES_HPP
#define TEAMVOICES_HPP

#include <cstdint>

/* The voice lines that name a team. The original game has them for teams 1 to 4 (female voice only). Teams 5 to 8
 * play recordings of their own when the files are in the game data folder (or in the user folder or next to the
 * game), named team<5-8>-<color>-<line>[-<variant>].wav as listed in README.md, e.g. team5-yellow-left-game-1.wav.
 * Without the files the teams 5 to 8 stay silent, as before.
 */
enum TeamVoice : int32_t {
    /* "<team> has left the game", two wordings */
    TEAM_VOICE_LEFT_GAME,
    /* "<team> has built an eco-sphere" */
    TEAM_VOICE_ECO_SPHERE,
    /* "<team> has taken the lead" */
    TEAM_VOICE_LEAD,
    /* "<team> has ended its turn" */
    TEAM_VOICE_ENDED_TURN,
    TEAM_VOICE_COUNT
};

void TeamVoices_Play(uint16_t team, TeamVoice voice);

#endif /* TEAMVOICES_HPP */
