#include "DecoratorEngine.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <utility>

using namespace geode::prelude;

void DecoratorEngine::applyLayering(GameObject* obj, int editorLayer, ZLayer zLayer, int zOrder, bool noGlow) {
    if (!obj) return;
    obj->m_editorLayer = editorLayer;
    obj->m_zLayer = zLayer;
    obj->m_zOrder = zOrder;
    obj->m_hasNoGlow = noGlow;
}

static void setupColorChannel(LevelEditorLayer* editor, int channelID, ccColor3B color, bool blending, float opacity = 1.f) {
    if (!editor || !editor->m_levelSettings || !editor->m_levelSettings->m_effectManager) return;
    if (auto* ca = editor->m_levelSettings->m_effectManager->getColorAction(channelID)) {
        ca->m_fromColor = color;
        ca->m_toColor = color;
        ca->m_blending = blending;
        ca->m_fromOpacity = opacity;
        ca->m_toOpacity = opacity;
    }
}

// Garantiza que NUNCA se coloque un objeto con hitbox (orbes, dash, portales, sólidos)
static GameObject* createSafeDeco(LevelEditorLayer* editor, int objID, CCPoint pos) {
    auto* obj = editor->createObject(objID, pos, false);
    if (!obj) return nullptr;
    if (obj->m_objectType != GameObjectType::Decoration) {
        editor->removeObject(obj, true);
        return nullptr;
    }
    return obj;
}

static CCPoint rotateOffset(float dx, float dy, float rotDeg) {
    float rad = -CC_DEGREES_TO_RADIANS(rotDeg);
    float c = std::cos(rad);
    float s = std::sin(rad);
    return { dx * c - dy * s, dx * s + dy * c };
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
    int triggerLayer = config.baseEditorLayer + 5;

    // Canal 1000: Fondo (BG)
    if (auto* bg = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY }, false))) {
        bg->m_triggerTargetColor = config.bgColor;
        bg->m_targetGroupID = 1000;
        bg->m_duration = 0.35f;
        applyLayering(bg, triggerLayer, ZLayer::T1, 1, true);
        createdObjs->addObject(bg);
    }

    // Canal 101: Base oscura de bloques
    if (auto* col1 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 30.f }, false))) {
        col1->m_triggerTargetColor = config.primaryColor;
        col1->m_targetGroupID = 101;
        col1->m_duration = 0.25f;
        applyLayering(col1, triggerLayer, ZLayer::T1, 2, true);
        createdObjs->addObject(col1);
    }

    // Canal 102: Bordes neón y detalles
    if (auto* col2 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 60.f }, false))) {
        col2->m_triggerTargetColor = config.secondaryColor;
        col2->m_targetGroupID = 102;
        col2->m_duration = 0.25f;
        applyLayering(col2, triggerLayer, ZLayer::T1, 3, true);
        createdObjs->addObject(col2);
    }

    // Canal 103: Glow con Pulse Trigger al ritmo
    if (config.useGlow) {
        if (auto* pulse = static_cast<EffectGameObject*>(editor->createObject(1006, { triggerX + 30.f, baseY + 90.f }, false))) {
            pulse->m_triggerTargetColor = config.glowColor;
            pulse->m_targetGroupID = 103;
            pulse->m_fadeInDuration = 0.08f;
            pulse->m_holdDuration = 0.12f;
            pulse->m_fadeOutDuration = 0.35f;
            applyLayering(pulse, triggerLayer, ZLayer::T1, 4, true);
            createdObjs->addObject(pulse);
        }
    }
}

int DecoratorEngine::decorate(EditorUI* ui, StyleConfig const& config) {
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) return 0;

    CCArray* targets = config.decorateWholeLevel ? editor->m_objects : ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    setupColorChannel(editor, 1000, config.bgColor, false, 1.f);
    setupColorChannel(editor, 101, config.primaryColor, false, 1.f);
    setupColorChannel(editor, 102, config.secondaryColor, false, 1.f);
    setupColorChannel(editor, 103, config.glowColor, true, 0.45f);

    std::set<std::pair<int, int>> solidGrid;
    std::vector<GameObject*> solidBlocks;
    std::vector<GameObject*> hazards;

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj || obj->m_isDecoration) continue;
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxX = std::max(maxX, pos.x);
        maxY = std::max(maxY, pos.y);

        if (obj->m_objectType == GameObjectType::Solid) {
            if (std::abs(obj->getRotation()) < 0.5f) {
                int gx = static_cast<int>(std::round(pos.x / 30.f));
                int gy = static_cast<int>(std::round(pos.y / 30.f));
                solidGrid.insert({ gx, gy });
            }
            solidBlocks.push_back(obj);
        } else if (obj->m_objectType == GameObjectType::Hazard) {
            hazards.push_back(obj);
        }
    }

    if (solidBlocks.empty() && hazards.empty()) return 0;

    auto* createdObjs = CCArray::create();
    int decoratedCount = 0;

    for (size_t idx = 0; idx < solidBlocks.size(); ++idx) {
        auto* obj = solidBlocks[idx];
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool isAligned = std::abs(rot) < 0.5f;
        int gx = static_cast<int>(std::round(pos.x / 30.f));
        int gy = static_cast<int>(std::round(pos.y / 30.f));

        // 1. Base oscura en el bloque
        applyLayering(obj, config.baseEditorLayer, ZLayer::B1, -5, !config.useGlow);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        // 2. Relieve 3D rotado acorde al bloque
        if (config.use3DBevel) {
            auto off = rotateOffset(4.f, -4.f, rot);
            if (auto* bevel = createSafeDeco(editor, 211, { pos.x + off.x, pos.y + off.y })) {
                bevel->setRotation(rot);
                applyLayering(bevel, config.baseEditorLayer, ZLayer::B2, -12, true);
                if (bevel->m_baseColor) bevel->m_baseColor->m_colorID = 101;
                createdObjs->addObject(bevel);
                decoratedCount++;
            }
        }

        // 3. Detalle interno tecnológico (cuadrícula y barra diagonal sin tapar el bloque)
        if (auto* innerDot = createSafeDeco(editor, 211, pos)) {
            innerDot->setRotation(rot + ((idx % 2 == 0) ? 45.f : 0.f));
            innerDot->setScale(0.22f);
            applyLayering(innerDot, config.baseEditorLayer + 1, ZLayer::B1, 2, true);
            if (innerDot->m_baseColor) innerDot->m_baseColor->m_colorID = (idx % 3 == 0) ? 103 : 102;
            createdObjs->addObject(innerDot);
            decoratedCount++;
        }

        // 4. Bordes finos + Glow direccional rotado
        auto addEdge = [&](float localDx, float localDy, float localRot) {
            auto off = rotateOffset(localDx, localDy, rot);
            if (auto* edge = createSafeDeco(editor, 211, { pos.x + off.x, pos.y + off.y })) {
                edge->setRotation(rot + localRot);
                edge->setScaleX(1.0f);
                edge->setScaleY(0.08f);
                applyLayering(edge, config.baseEditorLayer + 2, ZLayer::T1, 10, true);
                if (edge->m_baseColor) edge->m_baseColor->m_colorID = 102;
                createdObjs->addObject(edge);
                decoratedCount++;
            }

            if (config.useGlow) {
                auto gOff = rotateOffset(localDx * 1.15f, localDy * 1.15f, rot);
                if (auto* glow = createSafeDeco(editor, 503, { pos.x + gOff.x, pos.y + gOff.y })) {
                    glow->setRotation(rot + localRot);
                    applyLayering(glow, config.baseEditorLayer + 3, ZLayer::T1, 20, false);
                    if (glow->m_baseColor) glow->m_baseColor->m_colorID = 103;
                    createdObjs->addObject(glow);
                    decoratedCount++;
                }
            }
        };

        if (!isAligned || !solidGrid.count({ gx, gy + 1 })) addEdge(0.f, 14.f, 0.f);
        if (!isAligned || !solidGrid.count({ gx, gy - 1 })) addEdge(0.f, -14.f, 180.f);
        if (!isAligned || !solidGrid.count({ gx - 1, gy })) addEdge(-14.f, 0.f, -90.f);
        if (!isAligned || !solidGrid.count({ gx + 1, gy })) addEdge(14.f, 0.f, 90.f);

        // 5. Partículas aéreas sutiles (estrellas/rombos sin hitbox)
        if (idx % 4 == 0 && (!isAligned || !solidGrid.count({ gx, gy + 1 }))) {
            auto airOff = rotateOffset(0.f, 45.f, rot);
            if (auto* star = createSafeDeco(editor, 211, { pos.x + airOff.x, pos.y + airOff.y })) {
                star->setRotation(45.f);
                star->setScale(0.14f);
                applyLayering(star, config.baseEditorLayer + 3, ZLayer::T1, 15, !config.useGlow);
                if (star->m_baseColor) star->m_baseColor->m_colorID = config.useGlow ? 103 : 102;
                createdObjs->addObject(star);
                decoratedCount++;
            }
        }
    }

    // 6. Pinchos/Hazards: coloreado acorde al estilo sin taparlos
    for (auto* spike : hazards) {
        applyLayering(spike, config.baseEditorLayer + 2, ZLayer::T1, 8, !config.useGlow);
        if (spike->m_baseColor) spike->m_baseColor->m_colorID = 101;
        if (spike->m_detailColor) spike->m_detailColor->m_colorID = 102;
        decoratedCount++;
    }

    if (decoratedCount > 0) {
        placeOrderedTriggers(editor, minX, maxX, maxY, config, createdObjs);
        editor->updateOptions();
        ui->updateButtons();
    }

    return decoratedCount;
}
