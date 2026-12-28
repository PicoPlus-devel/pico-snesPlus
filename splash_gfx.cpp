// The splash screen of the graphical menu
#include "menu_gfx.h"
#if FRENS_GFX_MENU
#include "splash_picture.h"
#include "metadata_code.h"
#include "repo_code.h"

void splashPage(MenuGfx::Splash &page)
{
    static const MenuGfx::Credit credits[] = {
        {"Based on Snes9x by", "the Snes9x team"},
        {"Snes9x port", "retro-go"},
        {"Pico port", "@frenskefrens"},
#if HSTX
        {"HDMI driver", "fliperama86"},
#else
        {"DVI driver", "@shuichi_takano"},
#endif
        {"NES/WII controllers", "@PaintYourDragon"},
        {nullptr, "@adafruit"},
        {"PCB design", "@johnedgarpark"},
        {nullptr, "DynaMight"},
    };
    page.picture = &splashPicture;
    page.clip = &splashPictureClip;
    page.title = "Pico-SNES+";
    page.subtitle = "Super Nintendo";
    page.credits = credits;
    page.creditCount = sizeof(credits) / sizeof(credits[0]);
    page.link = "github.com/PicoPlus-devel/pico-snesPlus";
    page.metadata = &metadataCode;
    page.repo = &repoCode;
}
#endif
