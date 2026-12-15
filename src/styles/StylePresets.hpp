#pragma once
#include <Geode/Geode.hpp>

enum class DecoStyle {
    Modern,
    NeonGlow,
    TechCyber,
    Minimalist
};

struct StyleConfig {
    DecoStyle style = DecoStyle::NeonGlow;
    bool useGlow = true;
    bool generateTriggers = true;
    bool decorateWholeLevel = false;
    int baseEditorLayer = 1;
    cocos2d::ccColor3B primaryColor = { 0, 220, 255 };
    cocos2d::ccColor3B secondaryColor = { 255, 40, 140 };
    cocos2d::ccColor3B glowColor = { 0, 255, 255 };
};

StyleConfig getPresetConfig(DecoStyle style);
