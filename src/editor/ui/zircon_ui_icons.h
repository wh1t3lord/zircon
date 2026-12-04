#pragma once

// Font Awesome 4 glyphs are merged into the editor's default font by the
// imgui pass. UTF-8 literals keep call sites allocation-free; the trailing
// literal split prevents a following ASCII hex digit joining the escape.
#define ZIRCON_UI_ICON_PLAY "\xEF\x81\x8B"
#define ZIRCON_UI_ICON_PAUSE "\xEF\x81\x8C"
#define ZIRCON_UI_ICON_STOP "\xEF\x81\x8D"
#define ZIRCON_UI_ICON_CUBE "\xEF\x86\xB2"
#define ZIRCON_UI_ICON_CUBES "\xEF\x86\xB3"
#define ZIRCON_UI_ICON_GRID "\xEF\x80\x8A"
#define ZIRCON_UI_ICON_QUAD "\xEF\x80\x89"
#define ZIRCON_UI_ICON_MAGNET "\xEF\x81\xB6"
#define ZIRCON_UI_ICON_VERTEX "\xEF\x84\x91"
#define ZIRCON_UI_ICON_EDGE "\xEF\x83\x81"
#define ZIRCON_UI_ICON_FACE "\xEF\x83\x88"
#define ZIRCON_UI_ICON_EXTRUDE "\xEF\x81\xA2"
#define ZIRCON_UI_ICON_BRIDGE "\xEF\x83\x81"
#define ZIRCON_UI_ICON_CUT "\xEF\x83\x84"
