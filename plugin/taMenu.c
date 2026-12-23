/*
 * Turnaround - the panel's menu bar.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/taEngine.md - "// notes §k" refers there.
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "synthlibTypes.h"
#include "synthlibVersion.h"
#include "contextMenu.h"
#include "alertDialog.h"

#include "synthlibPanelUi.h"
#include "taMenu.h"

#define ITEM           (tRgb)RGB_GREY_3
#define END_OF_MENU    (tMenuItem){NULL, (tRgb)RGB_BLACK, NULL, 0, NULL, 0, 0.0, NULL}

static void action_about(int index) {
    (void)index;
    SYNTHLIB_APP_INIT();
    show_alert("About", synthlib_about_text("Turnaround"));
}

static void action_start(int index) {
    (void)index;
    show_alert("Getting Started",
               "Put a copy on each track and set Track to what it carries. Or put one on the whole mix: it then plays every "
               "kind of fill itself, cutting the lows where a kick or bass would drop out.\n\n"
               "Every: a fill ends each so many bars, counted from the song's start, or Offset bars after it. Chance: how many of "
               "those get one. Layers: the most kinds in one fill. Variation: another number, another run of fills.\n\n"
               "FILLS are the kinds that may be drawn. NO TRACK: none of your copies can play that one.");
}

static void action_linked(int index) {
    (void)index;
    show_alert("Copies Together",
               "Copies with Link on share PHRASE and FILLS: change one and the rest follow, and all of them play the same fill. "
               "The other cards belong to each copy.\n\n"
               "A song played from the start has the same fills each time. A loop has others each time round.");
}

static void action_riser(int index) {
    (void)index;
    show_alert("Riser to MIDI",
               "MIDI Out sends the rise as a controller, 0 to 127, on channel 16 of a port called Turnaround. In the host, switch "
               "that port's remote control on and map the controller to any plug-in's dial.\n\n"
               "To map it without moving anything else, turn the other copies' MIDI Out off. Turn Level right down to send the "
               "controller alone.");
}

static void open_help_menu(tCoord anchor) {
    static tMenuItem items[5];

    items[0] = (tMenuItem){
        "Getting Started...", ITEM, action_start, 0, NULL, 0, 0.0, NULL
    };
    items[1] = (tMenuItem){
        "Copies Together...", ITEM, action_linked, 0, NULL, 0, 0.0, NULL
    };
    items[2] = (tMenuItem){
        "Riser to MIDI...", ITEM, action_riser, 0, NULL, 0, 0.0, NULL
    };
    items[3] = (tMenuItem){
        "About Turnaround...", ITEM, action_about, 0, NULL, 0, 0.0, NULL
    };
    items[4] = END_OF_MENU;
    open_context_menu(anchor, items, 0, 0.0);
}

const tMenuBarItem gTaMenuBar[] = {
    {"Controls", synthlib_panel_ui_open_controls_menu},
    {"Help",     open_help_menu                      },
    {NULL,       NULL                                },
};
