#pragma once
#include <Geode/Geode.hpp>
#include <vector>
#include <string>

struct StyleConfig {
    int id = 0;
    std::string name = "i n j u r y";
    std::string sectionLabel = "Unica";
    bool useGlow = true;
    bool generateTriggers = true;
    bool decorateWholeLevel = false;
    bool use3DBevel = true;
    int baseEditorLayer = 1;

    // Paleta real extraída del nivel
    cocos2d::ccColor3B primaryColor = { 3, 0, 35 };
    cocos2d::ccColor3B secondaryColor = { 29, 27, 208 };
    cocos2d::ccColor3B glowColor = { 126, 156, 255 };
    cocos2d::ccColor3B bgColor = { 0, 0, 0 };

    // IDs reales de GD 2.2091 usados en ese estilo
    int edgeGlowID = 503;
    int radialGlowID = 1888;
    int lineDetailID = 1754;
    int accentObjID = 1887;
    int airDecoID = 1764;
};

std::vector<StyleConfig> const& getAllStylePresets();
StyleConfig getPresetByIndex(int index);
