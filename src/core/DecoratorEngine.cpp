#include "DecoratorEngine.hpp"
#include <algorithm>
#include <limits>

using namespace geode::prelude;

void DecoratorEngine::applyLayering(GameObject* obj, int editorLayer, ZLayer zLayer, int zOrder, bool noGlow) {
    if (!obj) return;
    obj->m_editorLayer = editorLayer;
    obj->m_zLayer = zLayer;
    obj->m_zOrder = zOrder;
    obj->m_hasNoGlow = noGlow;
}

void DecoratorEngine::placeOrderedTriggers(
    LevelEditorLayer* editor,
    float minX,
    float maxX,
    float maxY,
    StyleConfig const& config,
    CCArray* createdObjs
) {
    if (!config.generateTriggers || !editor) return;

    float triggerX = std::max(0.f, minX - 30.f);
    float baseY = maxY + 150.f;
    int triggerLayer = config.baseEditorLayer + 4;

    if (auto* col1 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY }, false))) {
        col1->m_triggerTargetColor = config.primaryColor;
        col1->m_targetGroupID = 101;
        col1->m_duration = 0.25f;
        applyLayering(col1, triggerLayer, ZLayer::T1, 1, true);
        createdObjs->addObject(col1);
    }

    if (auto* col2 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 30.f }, false))) {
        col2->m_triggerTargetColor = config.secondaryColor;
        col2->m_targetGroupID = 102;
        col2->m_duration = 0.25f;
        applyLayering(col2, triggerLayer, ZLayer::T1, 2, true);
        createdObjs->addObject(col2);
    }

    if (config.useGlow) {
        if (auto* pulse = static_cast<EffectGameObject*>(editor->createObject(1006, { triggerX + 30.f, baseY + 60.f }, false))) {
            pulse->m_triggerTargetColor = config.glowColor;
            pulse->m_targetGroupID = 103;
            pulse->m_fadeInDuration = 0.1f;
            pulse->m_holdDuration = 0.15f;
            pulse->m_fadeOutDuration = 0.35f;
            applyLayering(pulse, triggerLayer, ZLayer::T1, 3, true);
            createdObjs->addObject(pulse);
        }
    }
}

int DecoratorEngine::decorate(EditorUI* ui, StyleConfig const& config) {
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) return 0;

    CCArray* targets = config.decorateWholeLevel ? editor->m_objects : ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();

    auto* createdObjs = CCArray::create();
    int decoratedCount = 0;

    int detailObjID = (config.style == DecoStyle::TechCyber) ? 1705 : 211;
    int glowObjID = 1011;

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj || obj->m_isDecoration) continue;

        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxX = std::max(maxX, pos.x);
        maxY = std::max(maxY, pos.y);

        applyLayering(obj, config.baseEditorLayer, ZLayer::B1, -5, !config.useGlow);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        if (auto* detail = editor->createObject(detailObjID, pos, false)) {
            applyLayering(detail, config.baseEditorLayer + 1, ZLayer::B1, 2, !config.useGlow);
            if (detail->m_baseColor) detail->m_baseColor->m_colorID = 102;
            createdObjs->addObject(detail);
            decoratedCount++;
        }

        if (config.useGlow) {
            if (auto* glow = editor->createObject(glowObjID, pos, false)) {
                applyLayering(glow, config.baseEditorLayer + 3, ZLayer::T1, 20, false);
                if (glow->m_baseColor) glow->m_baseColor->m_colorID = 103;
                createdObjs->addObject(glow);
                decoratedCount++;
            }
        }
    }

    if (decoratedCount > 0) {
        placeOrderedTriggers(editor, minX, maxX, maxY, config, createdObjs);
        editor->updateOptions();
        ui->updateButtons();
    }

    return decoratedCount;
}
