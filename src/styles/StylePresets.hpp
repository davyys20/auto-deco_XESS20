#pragma once
#include <Geode/Geode.hpp>
#include <vector>
#include <string>

struct StyleConfig {
    int id = 0;
    std::string name = "KOCMOC";
    bool useGlow = true;
    bool generateTriggers = true;
    bool decorateWholeLevel = false;
    bool use3DBevel = true;
    int baseEditorLayer = 1;
    cocos2d::ccColor3B primaryColor = { 16, 10, 32 };   // Relleno oscuro
    cocos2d::ccColor3B secondaryColor = { 210, 45, 255 }; // Bordes / Detalles
    cocos2d::ccColor3B glowColor = { 255, 80, 180 };    // Glow (Blending)
    cocos2d::ccColor3B bgColor = { 12, 5, 24 };         // Fondo del nivel
};

std::vector<StyleConfig> const& getAllStylePresets();
StyleConfig getPresetByIndex(int index);
