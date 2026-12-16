#pragma once
#include <Geode/Geode.hpp>
#include "../styles/StylePresets.hpp"

class DecoratorEngine {
public:
    static int decorate(EditorUI* ui, StyleConfig const& config);
    static int exportTemplateToClipboard(EditorUI* ui);

private:
    static void applyLayering(GameObject* obj, int editorLayer, ZLayer zLayer, int zOrder, bool noGlow);
    static void placeOrderedTriggers(LevelEditorLayer* editor, float minX, float maxX, float maxY, StyleConfig const& config, cocos2d::CCArray* createdObjs);
};
