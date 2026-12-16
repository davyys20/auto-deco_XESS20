#pragma once
#include <Geode/Geode.hpp>
#include <string>

class DecoratorEngine {
public:
    static std::string buildAIPayload(
        EditorUI* ui,
        std::string const& userPrompt,
        bool useGlow,
        bool useRefImage,
        bool wholeLevel,
        std::string& outError
    );

    static int applyAIResponse(
        EditorUI* ui,
        std::string const& rawResponseBody,
        bool hideLayout,
        bool useGlow,
        bool wholeLevel,
        std::string& outError
    );

private:
    static void applyLayering(GameObject* obj, int editorLayer, ZLayer zLayer, int zOrder, bool noGlow);
};
