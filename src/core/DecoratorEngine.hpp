#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <vector>

struct ModuleObj {
    int objectID = 211;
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

struct ModuleColor {
    int channelID = 0;
    cocos2d::ccColor3B color = { 255, 255, 255 };
    bool blending = false;
    float opacity = 1.f;
};

struct DecoModule {
    std::string sourceLevel;
    std::vector<ModuleColor> colors;
    std::vector<ModuleObj> objects;
};

class DecoratorEngine {
public:
    // --- MODO 1: IMAGE2GD ---
    static int convertImageToGD(
        EditorUI* ui,
        int maxObjects,
        float targetBlocksWidth,
        bool ignoreBlackBg,
        bool addGlowPass,
        std::string& outError
    );

    // --- MODO 2: MODULOS REALES (0 = Relleno, 1 = Borde, 2 = Adorno) ---
    static int captureModule(EditorUI* ui, int slot);
    static int getModuleCount(int slot);
    static std::string getModuleLabel(int slot);
    static int decorateWithModules(EditorUI* ui, bool hideLayout, bool useGlow, bool wholeLevel);

private:
    static void applyLayering(GameObject* obj, int editorLayer, ZLayer zLayer, int zOrder, bool noGlow);
    static void loadModulesIfNeeded();
    static void saveModulesToDisk();
};
