/* Copyright (c) 2022 M.A.X. Port Team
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

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_main.h>

#include "autoplay.hpp"
#include "crash_reporter.hpp"
#include "menu.hpp"
#include "movie.hpp"
#include "resource_manager.hpp"
#include "sound_manager.hpp"
#include "transport.hpp"

#ifdef NDEBUG
/* Release builds keep their assertions (SDL_ASSERT_LEVEL 2) but never stop the game with SDL's Abort/Retry/Ignore box,
 * which can look like a hang in full screen: each failed assertion is logged once and the game goes on. Debug builds
 * keep the box.
 */
static SDL_AssertState SDLCALL Main_AssertionHandler(const SDL_AssertData* data, void* userdata) {
    (void)userdata;

    SDL_Log("Assertion failed: '%s' in %s at %s:%i.", data->condition, data->function, data->filename, data->linenum);

    return SDL_ASSERTION_ALWAYS_IGNORE;
}
#endif

int main(int argc, char* argv[]) {
#ifdef NDEBUG
    SDL_SetAssertionHandler(Main_AssertionHandler, nullptr);
#endif

    try {
        ResourceManager_InitResources();

        /* a development switch for computer-only test games, never returns */
        if (Autoplay_IsOn()) {
            Autoplay_Run();
        }

        if (!Transport_Init()) {
            SDL_Log("Transport_Init() failed, networked play is unavailable.");
        }

        if (Movie_PlayIntro()) {
            menu_draw_logo(ILOGO, 3000);
        }

        ResourceManager_GetSoundManager().PlayMusic(MAIN_MSC, false);
        menu_draw_logo(MLOGO, 3000);

        main_menu();

    } catch (const std::exception& e) {
        SDL_Log("Unhandled exception: %s.", e.what());

        ResourceManager_Exit();

        return EXIT_FAILURE;

    } catch (...) {
        SDL_Log("Unhandled exception of unknown type.");

        ResourceManager_Exit();

        return EXIT_FAILURE;
    }

    CrashReporter_Shutdown();

    return EXIT_SUCCESS;
}
