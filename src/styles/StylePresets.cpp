#include "StylePresets.hpp"

std::vector<StyleConfig> const& getAllStylePresets() {
    static const std::vector<StyleConfig> presets = {
        { 0,  "KOCMOC",              true,  true, false, true, 1, {16,10,32},   {220,50,255},  {255,90,190},  {10,4,22} },
        { 1,  "GRIEF",               true,  true, false, true, 1, {18,6,8},    {220,20,30},   {255,60,40},   {14,2,4} },
        { 2,  "Tidal Wave",          true,  true, false, true, 1, {12,55,95},   {0,220,255},   {140,255,255}, {8,40,85} },
        { 3,  "Limbo",               true,  true, false, true, 1, {15,15,22},   {255,180,40},  {255,90,120},  {10,10,16} },
        { 4,  "Acheron",             true,  true, false, true, 1, {20,10,10},   {180,30,30},   {255,70,50},   {12,4,4} },
        { 5,  "Slaughterhouse",      true,  true, false, true, 1, {12,4,4},    {255,0,20},    {255,40,40},   {8,0,0} },
        { 6,  "Firework",            true,  true, false, true, 1, {18,18,22},   {220,220,240}, {255,255,255}, {10,10,14} },
        { 7,  "Sakupen Circles",     true,  true, false, true, 1, {28,6,12},    {255,30,80},   {255,90,140},  {18,2,8} },
        { 8,  "Bloodlust",           true,  true, false, true, 1, {24,4,4},    {200,15,15},   {255,50,30},   {15,0,0} },
        { 9,  "Tartarus",            true,  true, false, true, 1, {22,12,8},    {230,90,20},   {255,140,40},  {14,6,2} },
        { 10, "Zodiac",              true,  true, false, true, 1, {18,22,40},   {70,220,255},  {160,255,255}, {10,14,30} },
        { 11, "Kenos",               true,  true, false, true, 1, {20,6,28},    {210,30,190},  {255,80,220},  {12,2,18} },
        { 12, "Crimson Planet",      true,  true, false, true, 1, {25,6,10},    {230,25,65},   {255,80,100},  {15,2,5} },
        { 13, "Sonic Wave",          true,  true, false, true, 1, {8,18,48},    {20,120,255},  {80,200,255},  {4,10,32} },
        { 14, "Cosmic Cyclone",      true,  true, false, true, 1, {12,16,42},   {90,140,255},  {170,210,255}, {6,10,28} },
        { 15, "Black Blizzard",      false, true, false, true, 1, {12,12,14},   {235,235,235}, {255,255,255}, {8,8,10} },
        { 16, "Cold Sweat",          true,  true, false, true, 1, {14,26,38},   {120,220,255}, {200,245,255}, {8,18,28} },
        { 17, "Rust",                false, true, false, true, 1, {42,24,14},   {195,115,55},  {230,150,80},  {28,16,10} },
        { 18, "Nhelv",               true,  true, false, true, 1, {16,18,24},   {255,70,130},  {90,230,255},  {10,10,16} },
        { 19, "Requiem",             true,  true, false, true, 1, {20,8,24},    {255,40,90},   {255,120,160}, {12,4,14} },
        { 20, "Edge of Destiny",     true,  true, false, true, 1, {18,12,32},   {255,140,40},  {120,200,255}, {10,8,24} },
        { 21, "Avernus",             true,  true, false, true, 1, {26,8,6},    {255,80,20},   {255,170,50},  {18,4,2} },
        { 22, "Tunnel of Despair",   true,  true, false, true, 1, {16,18,22},   {160,180,200}, {220,240,255}, {10,12,16} },
        { 23, "Silent Clubstep",     false, true, false, true, 1, {18,18,20},   {200,40,40},   {255,80,80},   {10,10,12} },
        { 24, "Abyss of Darkness",   true,  true, false, true, 1, {10,12,24},   {80,100,255},  {150,180,255}, {5,6,16} },
        { 25, "Oblivion",            true,  true, false, true, 1, {16,20,28},   {140,200,255}, {210,240,255}, {8,12,20} },
        { 26, "Hard Machine",        true,  true, false, true, 1, {22,24,28},   {255,190,30},  {255,220,100}, {14,16,20} },
        { 27, "Trueffet",            true,  true, false, true, 1, {14,24,20},   {40,220,150},  {120,255,200}, {8,16,12} },
        { 28, "The Golden",          true,  true, false, true, 1, {24,28,16},   {170,220,70},  {220,255,130}, {14,18,10} },
        { 29, "Cognition",           true,  true, false, true, 1, {18,20,26},   {240,120,60},  {255,180,100}, {10,12,18} },
        { 30, "Thinking Space",      true,  true, false, true, 1, {24,10,16},   {230,50,120},  {255,120,170}, {14,4,8} },
        { 31, "Arcturus",            true,  true, false, true, 1, {22,4,6},    {255,20,30},   {255,80,60},   {12,2,2} },
        { 32, "Deimos",              true,  true, false, true, 1, {18,10,30},   {180,60,255},  {220,140,255}, {10,4,20} },
        { 33, "Aerial Gleam",        true,  true, false, true, 1, {12,28,44},   {60,230,255},  {180,255,255}, {6,18,32} },
        { 34, "Spectre",             true,  true, false, true, 1, {16,14,28},   {120,180,255}, {200,120,255}, {10,8,20} },
        { 35, "Menace",              true,  true, false, true, 1, {22,12,22},   {255,60,150},  {255,140,200}, {14,6,14} },
        { 36, "Anathema",            true,  true, false, true, 1, {14,18,28},   {255,90,60},   {255,170,90},  {8,10,20} },
        { 37, "Every End",           false, false,false, false,1, {20,20,20},   {255,255,255}, {255,255,255}, {12,12,12} },
        { 38, "Nullscapes",          true,  true, false, true, 1, {12,12,16},   {255,255,255}, {160,180,255}, {6,6,10} },
        { 39, "Amethyst",            true,  true, false, true, 1, {24,10,38},   {190,70,255},  {230,150,255}, {14,4,26} },
        { 40, "White Space",         false, true, false, true, 1, {235,235,240}, {30,30,40},    {255,80,100},  {245,245,250} },
        { 41, "Change of Scene",     true,  true, false, true, 1, {22,14,32},   {255,190,60},  {100,220,255}, {14,8,24} },
        { 42, "ISpyWithMyLittleEye", true,  true, false, true, 1, {18,8,24},    {255,40,90},   {255,255,255}, {10,2,14} },
        { 43, "B (Bee)",             false, true, false, true, 1, {40,30,10},   {255,210,30},  {255,240,120}, {28,22,8} },
        { 44, "Nine Circles",        true,  true, false, true, 1, {18,18,24},   {255,50,50},   {255,120,120}, {10,10,14} },
        { 45, "Future Funk",         true,  true, false, true, 1, {26,18,46},   {255,110,200}, {80,240,255},  {18,12,36} },
        { 46, "Acu",                 false, true, false, true, 1, {24,20,38},   {255,130,180}, {130,230,255}, {18,14,30} },
        { 47, "XO",                  false, true, false, false,1, {22,22,24},   {230,230,230}, {255,255,255}, {14,14,16} },
        { 48, "Ultra Violence",      true,  true, false, true, 1, {26,8,18},    {255,50,140},  {140,80,255},  {16,4,12} },
        { 49, "Dead Code",           true,  true, false, true, 1, {20,8,28},    {255,55,140},  {255,210,70},  {12,4,18} }
    };
    return presets;
}

StyleConfig getPresetByIndex(int index) {
    auto const& all = getAllStylePresets();
    if (index < 0 || index >= static_cast<int>(all.size())) return all[0];
    return all[index];
}
