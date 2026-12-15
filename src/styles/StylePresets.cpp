#include "StylePresets.hpp"

StyleConfig getPresetConfig(DecoStyle style) {
    StyleConfig cfg;
    cfg.style = style;

    switch (style) {
        case DecoStyle::Modern:
            cfg.useGlow = false;
            cfg.generateTriggers = true;
            cfg.primaryColor = { 240, 244, 248 };
            cfg.secondaryColor = { 45, 135, 255 };
            cfg.glowColor = { 120, 190, 255 };
            break;

        case DecoStyle::NeonGlow:
            cfg.useGlow = true;
            cfg.generateTriggers = true;
            cfg.primaryColor = { 15, 18, 35 };
            cfg.secondaryColor = { 255, 40, 140 };
            cfg.glowColor = { 0, 245, 255 };
            break;

        case DecoStyle::TechCyber:
            cfg.useGlow = true;
            cfg.generateTriggers = true;
            cfg.primaryColor = { 28, 36, 48 };
            cfg.secondaryColor = { 0, 210, 160 };
            cfg.glowColor = { 0, 255, 190 };
            break;

        case DecoStyle::Minimalist:
            cfg.useGlow = false;
            cfg.generateTriggers = false;
            cfg.primaryColor = { 25, 25, 25 };
            cfg.secondaryColor = { 255, 255, 255 };
            cfg.glowColor = { 200, 200, 200 };
            break;
    }
    return cfg;
}
