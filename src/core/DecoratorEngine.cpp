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

    if (auto* bg = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY }, false))) {
        bg->m_triggerTargetColor = config.bgColor;
        bg->m_targetGroupID = 1000;
        bg->m_duration = 0.35f;
        applyLayering(bg, triggerLayer, ZLayer::T1, 1, true);
        createdObjs->addObject(bg);
    }

    if (auto* col1 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 30.f }, false))) {
        col1->m_triggerTargetColor = config.primaryColor;
        col1->m_targetGroupID = 101;
        col1->m_duration = 0.25f;
        applyLayering(col1, triggerLayer, ZLayer::T1, 2, true);
        createdObjs->addObject(col1);
    }

    if (auto* col2 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 60.f }, false))) {
        col2->m_triggerTargetColor = config.secondaryColor;
        col2->m_targetGroupID = 102;
        col2->m_duration = 0.25f;
        applyLayering(col2, triggerLayer, ZLayer::T1, 3, true);
        createdObjs->addObject(col2);
    }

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

    // Glow intenso (0.90) y bloom ambiental (0.42) con Blending
    setupColorChannel(editor, 1000, config.bgColor, false, 1.f);
    setupColorChannel(editor, 101, config.primaryColor, false, 1.f);
    setupColorChannel(editor, 102, config.secondaryColor, false, 1.f);
    setupColorChannel(editor, 103, config.glowColor, true, 0.90f);
    setupColorChannel(editor, 104, config.glowColor, true, 0.42f);

    std::set<std::pair<int, int>> solidGrid;
    std::vector<GameObject*> solidBlocks;
    std::vector<GameObject*> slopes;
    std::vector<GameObject*> hazards;
    std::vector<GameObject*> decoOutlines;

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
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
        } else if (obj->m_objectType == GameObjectType::Slope) {
            slopes.push_back(obj);
        } else if (obj->m_objectType == GameObjectType::Hazard) {
            hazards.push_back(obj);
        } else if (obj->m_objectType == GameObjectType::Decoration) {
            decoOutlines.push_back(obj);
        }
    }

    if (solidBlocks.empty() && slopes.empty() && hazards.empty() && decoOutlines.empty()) return 0;

    auto* createdObjs = CCArray::create();
    int decoratedCount = 0;

    auto addLine = [&](CCPoint center, float rot, float localDx, float localDy, float localRot, float scaleX, float scaleY, int colorID, int zOrd) {
        auto off = rotateOffset(localDx, localDy, rot);
        if (auto* line = createSafeDeco(editor, 211, { center.x + off.x, center.y + off.y })) {
            line->setRotation(rot + localRot);
            line->setScaleX(scaleX);
            line->setScaleY(scaleY);
            applyLayering(line, config.baseEditorLayer + 2, ZLayer::T1, zOrd, true);
            if (line->m_baseColor) line->m_baseColor->m_colorID = colorID;
            createdObjs->addObject(line);
            decoratedCount++;
        }
    };

    auto addGlowBloom = [&](CCPoint pos, float rot, float scale, int colorID, int zOrd) {
        if (!config.useGlow) return;
        if (auto* glow = createSafeDeco(editor, 503, pos)) {
            glow->setRotation(rot);
            glow->setScale(scale);
            applyLayering(glow, config.baseEditorLayer + 3, ZLayer::T1, zOrd, false);
            if (glow->m_baseColor) glow->m_baseColor->m_colorID = colorID;
            createdObjs->addObject(glow);
            decoratedCount++;
        }
    };

    // --- 1. BLOQUES SÓLIDOS CON TEMÁTICA DIFERENCIADA ---
    for (size_t idx = 0; idx < solidBlocks.size(); ++idx) {
        auto* obj = solidBlocks[idx];
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool isAligned = std::abs(rot) < 0.5f;
        int gx = static_cast<int>(std::round(pos.x / 30.f));
        int gy = static_cast<int>(std::round(pos.y / 30.f));

        applyLayering(obj, config.baseEditorLayer, ZLayer::B1, -5, !config.useGlow);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        if (config.use3DBevel) {
            auto off = rotateOffset(5.f, -5.f, rot);
            if (auto* bevel = createSafeDeco(editor, 211, { pos.x + off.x, pos.y + off.y })) {
                bevel->setRotation(rot);
                applyLayering(bevel, config.baseEditorLayer, ZLayer::B2, -12, true);
                if (bevel->m_baseColor) bevel->m_baseColor->m_colorID = 101;
                createdObjs->addObject(bevel);
                decoratedCount++;
            }
        }

        switch (config.theme) {
            case DecoTheme::HellGrief: {
                // Runas en X, pilares y núcleos rojos intensos + cadenas colgantes
                if (idx % 2 == 0) {
                    addLine(pos, rot, 0.f, 0.f, 45.f, 0.78f, 0.08f, 102, 4);
                    addLine(pos, rot, 0.f, 0.f, -45.f, 0.78f, 0.08f, 102, 4);
                } else {
                    addLine(pos, rot, -6.f, 0.f, 90.f, 0.80f, 0.08f, 102, 4);
                    addLine(pos, rot, 6.f, 0.f, 90.f, 0.80f, 0.08f, 102, 4);
                }
                addGlowBloom(pos, rot, 1.3f, 103, 12);
                // Cadenas colgantes debajo de bloques sin vecino inferior
                if (isAligned && !solidGrid.count({ gx, gy - 1 }) && idx % 3 == 0) {
                    addLine(pos, 0.f, 0.f, -28.f, 90.f, 0.9f, 0.07f, 102, 3);
                }
                break;
            }
            case DecoTheme::CosmicNebula: {
                // Marco brillante + estrella de 4 puntas + neblina espacial
                addLine(pos, rot, 0.f, 9.f, 0.f, 0.65f, 0.06f, 102, 4);
                addLine(pos, rot, 0.f, -9.f, 0.f, 0.65f, 0.06f, 102, 4);
                addGlowBloom(pos, rot + 45.f, 1.5f, 103, 14);
                if (idx % 3 == 0) {
                    auto starPos = pos + rotateOffset(0.f, 42.f, rot);
                    addLine(starPos, 0.f, 0.f, 0.f, 0.f, 0.35f, 0.05f, 103, 15);
                    addLine(starPos, 0.f, 0.f, 0.f, 90.f, 0.35f, 0.05f, 103, 15);
                }
                break;
            }
            case DecoTheme::NineCircles: {
                // Bandas diagonales estilo Nine Circles + brillo fuerte
                addLine(pos, rot, -4.f, 0.f, 45.f, 0.90f, 0.14f, 102, 4);
                addLine(pos, rot, 4.f, 0.f, 45.f, 0.90f, 0.14f, 103, 5);
                break;
            }
            case DecoTheme::TechCyber: {
                // Circuitos en L + cuadrícula interior
                addLine(pos, rot, -8.f, 8.f, 0.f, 0.45f, 0.07f, 102, 4);
                addLine(pos, rot, -8.f, 0.f, 90.f, 0.45f, 0.07f, 102, 4);
                addLine(pos, rot, 8.f, -8.f, 0.f, 0.45f, 0.07f, 103, 4);
                break;
            }
            case DecoTheme::OceanWave: {
                // Ondas diagonales suaves + burbujas flotantes
                addLine(pos, rot, 0.f, 4.f, 15.f, 0.80f, 0.07f, 102, 4);
                addLine(pos, rot, 0.f, -4.f, 15.f, 0.80f, 0.07f, 103, 4);
                if (idx % 4 == 0) addGlowBloom(pos + rotateOffset(0.f, 40.f, rot), 0.f, 0.7f, 103, 15);
                break;
            }
            case DecoTheme::ModernClean: {
                // Minimalista limpio: acento geométrico único
                addLine(pos, rot, 0.f, 7.f, 0.f, 0.55f, 0.10f, 102, 4);
                break;
            }
        }

        // Bordes exteriores + Glow direccional visible
        auto addEdge = [&](float localDx, float localDy, float localRot) {
            float edgeThick = (config.theme == DecoTheme::NineCircles) ? 0.12f : 0.08f;
            addLine(pos, rot, localDx, localDy, localRot, 1.0f, edgeThick, 102, 10);
            if (config.useGlow) {
                auto gOff = rotateOffset(localDx * 1.2f, localDy * 1.2f, rot);
                addGlowBloom({ pos.x + gOff.x, pos.y + gOff.y }, rot + localRot, 1.5f, 103, 20);
            }
        };

        if (!isAligned || !solidGrid.count({ gx, gy + 1 })) addEdge(0.f, 14.f, 0.f);
        if (!isAligned || !solidGrid.count({ gx, gy - 1 })) addEdge(0.f, -14.f, 180.f);
        if (!isAligned || !solidGrid.count({ gx - 1, gy })) addEdge(-14.f, 0.f, -90.f);
        if (!isAligned || !solidGrid.count({ gx + 1, gy })) addEdge(14.f, 0.f, 90.f);

        // Atmósfera / Bloom envolvente grande
        if (config.useGlow && idx % 3 == 0) {
            addGlowBloom(pos, rot + 45.f, 3.2f, 104, 25);
        }
    }

    // --- 2. RAMPAS (SLOPES) ---
    for (size_t idx = 0; idx < slopes.size(); ++idx) {
        auto* sl = slopes[idx];
        auto pos = sl->getPosition();
        float rot = sl->getRotation();

        applyLayering(sl, config.baseEditorLayer, ZLayer::B1, -4, !config.useGlow);
        if (sl->m_baseColor) sl->m_baseColor->m_colorID = 101;
        if (sl->m_detailColor) sl->m_detailColor->m_colorID = 102;

        addLine(pos, rot, 0.f, 0.f, 45.f, 0.90f, 0.08f, 102, 8);
        if (config.useGlow) addGlowBloom(pos, rot + 45.f, 1.8f, 103, 18);
        decoratedCount++;
    }

    // --- 3. CONTORNOS BLANCOS DEL LAYOUT (DECORATION) ---
    for (size_t idx = 0; idx < decoOutlines.size(); ++idx) {
        auto* dec = decoOutlines[idx];
        applyLayering(dec, config.baseEditorLayer + 2, ZLayer::T1, 10, !config.useGlow);
        if (dec->m_baseColor) dec->m_baseColor->m_colorID = 102;
        if (dec->m_detailColor) dec->m_detailColor->m_colorID = 103;
        if (config.useGlow && idx % 2 == 0) addGlowBloom(dec->getPosition(), dec->getRotation(), 1.6f, 104, 16);
        decoratedCount++;
    }

    // --- 4. PINCHOS Y SIERRAS (HAZARDS) ---
    for (size_t idx = 0; idx < hazards.size(); ++idx) {
        auto* spike = hazards[idx];
        applyLayering(spike, config.baseEditorLayer + 2, ZLayer::T1, 8, !config.useGlow);
        if (spike->m_baseColor) spike->m_baseColor->m_colorID = 101;
        if (spike->m_detailColor) spike->m_detailColor->m_colorID = 102;
        if (config.useGlow) addGlowBloom(spike->getPosition(), spike->getRotation(), 1.7f, 103, 6);
        decoratedCount++;
    }

    if (decoratedCount > 0) {
        placeOrderedTriggers(editor, minX, maxX, maxY, config, createdObjs);
        editor->updateOptions();
        ui->updateButtons();
    }

    return decoratedCount;
}
