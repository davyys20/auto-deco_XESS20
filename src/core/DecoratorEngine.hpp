#pragma once
#include <Geode/Geode.hpp>
#include "../styles/StylePresets.hpp"
#include <string>
#include <vector>

struct PrefabObjData {
    int objectID = 0;
    float dx = 0.f;
    float dy = 0.f;
    float rot = 0.f;
    float scaleX = 1.f;
    float scaleY = 1.f;
    bool flipX = false;
    bool flipY = false;
    int zLayer = 0;
    int zOrder = 0;
    int color1 = 0;
    int color2 = 0;
    bool noGlow = false;
};

struct PrefabColorData {
    int channelID = 0;
    cocos2d::ccColor3B color = { 255, 255, 255 };
    bool blending = false;
    float opacity = 1.f;
};

struct SavedPrefab {
    std::string name;
    float width = 90.f;
    float height = 90.f;
    cocos2d::ccColor3B previewColor1 = { 60, 120, 255 };
    cocos2d::ccColor3B previewColor2 = { 20, 40, 120 };
    cocos2d::ccColor3B previewGlow = { 160, 210, 255 };
    std::vector<PrefabColorData> colors;
    std::vector<PrefabObjData> objects;
};

class DecoratorEngine {
public:
    static int decorate(EditorUI* ui, StyleConfig const& config);
    static int exportTemplateToClipboard(EditorUI* ui);

    // Sistema de Prefabs Reales
    static int capturePrefabFromSelection(EditorUI* ui);
    static int stampPrefab(EditorUI* ui, int prefabIndex, StyleConfig const& options);
    static std::vector<SavedPrefab> const& getSavedPrefabs();
    static bool deletePrefab(int prefabIndex);

private:
    static void applyLayering(GameObject* obj, int editorLayer, ZLayer zLayer, int zOrder, bool noGlow);
    static void placeOrderedTriggers(LevelEditorLayer* editor, float minX, float maxX, float maxY, StyleConfig const& config, cocos2d::CCArray* createdObjs);
    static void loadPrefabsIfNeeded();
    static void savePrefabsToDisk();
};
