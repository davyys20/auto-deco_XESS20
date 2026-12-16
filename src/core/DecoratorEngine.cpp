#include "DecoratorEngine.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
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

static CCPoint rotateVec(float dx, float dy, float rotDeg) {
    float rad = -CC_DEGREES_TO_RADIANS(rotDeg);
    float c = std::cos(rad);
    float s = std::sin(rad);
    return { dx * c - dy * s, dx * s + dy * c };
}

static float normalToDeg(float nx, float ny) {
    return CC_RADIANS_TO_DEGREES(std::atan2(nx, ny));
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

    setupColorChannel(editor, 1000, config.bgColor, false, 1.f);
    setupColorChannel(editor, 101, config.primaryColor, false, 1.f);
    setupColorChannel(editor, 102, config.secondaryColor, false, 1.f);
    setupColorChannel(editor, 103, config.glowColor, true, 0.90f);
    setupColorChannel(editor, 104, config.glowColor, true, 0.38f);

    std::set<std::pair<int, int>> solidGrid;
    std::vector<GameObject*> solidBlocks;
    std::vector<GameObject*> slopes;
    std::vector<GameObject*> hazards;
    std::vector<GameObject*> decoOutlines;
    std::map<int, std::pair<float, float>> sliceMinMaxY;

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxX = std::max(maxX, pos.x);
        maxY = std::max(maxY, pos.y);

        int slice = static_cast<int>(std::floor(pos.x / 90.f));
        if (!sliceMinMaxY.count(slice)) {
            sliceMinMaxY[slice] = { pos.y, pos.y };
        } else {
            sliceMinMaxY[slice].first = std::min(sliceMinMaxY[slice].first, pos.y);
            sliceMinMaxY[slice].second = std::max(sliceMinMaxY[slice].second, pos.y);
        }

        if (obj->m_objectType == GameObjectType::Solid) {
            if (std::abs(obj->getRotation()) < 0.5f) {
                solidGrid.insert({ static_cast<int>(std::round(pos.x / 30.f)), static_cast<int>(std::round(pos.y / 30.f)) });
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

    auto isCeiling = [&](CCPoint pos) {
        int slice = static_cast<int>(std::floor(pos.x / 90.f));
        auto it = sliceMinMaxY.find(slice);
        if (it == sliceMinMaxY.end()) return false;
        return pos.y > (it->second.first + it->second.second) * 0.5f;
    };

    auto* createdObjs = CCArray::create();
    int decoratedCount = 0;

    auto addDecoObj = [&](int id, CCPoint pos, float rotDeg, float sx, float sy, int layerOff, ZLayer zl, int zo, int cid, bool noGlow) {
        auto* d = createSafeDeco(editor, id, pos);
        if (!d) d = createSafeDeco(editor, 211, pos);
        if (!d) return;
        d->setRotation(rotDeg);
        d->setScaleX(sx);
        d->setScaleY(sy);
        applyLayering(d, config.baseEditorLayer + layerOff, zl, zo, noGlow);
        if (d->m_baseColor) d->m_baseColor->m_colorID = cid;
        createdObjs->addObject(d);
        decoratedCount++;
    };

    auto addDirectionalGlow = [&](CCPoint pos, float nx, float ny, float dist, float sx, float sy, int cid, int zo) {
        if (!config.useGlow) return;
        float len = std::hypot(nx, ny);
        if (len < 0.001f) return;
        float ux = nx / len, uy = ny / len;
        addDecoObj(config.edgeGlowID, { pos.x + ux * dist, pos.y + uy * dist }, normalToDeg(ux, uy), sx, sy, 3, ZLayer::T1, zo, cid, false);
    };

    // --- 1. BLOQUES SÓLIDOS ---
    for (size_t idx = 0; idx < solidBlocks.size(); ++idx) {
        auto* obj = solidBlocks[idx];
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool isAligned = std::abs(rot) < 0.5f;
        int gx = static_cast<int>(std::round(pos.x / 30.f));
        int gy = static_cast<int>(std::round(pos.y / 30.f));
        bool ceiling = isCeiling(pos);

        applyLayering(obj, config.baseEditorLayer, ZLayer::B1, -5, !config.useGlow);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        if (config.use3DBevel) {
            auto off = rotateVec(5.f, -5.f, rot);
            addDecoObj(211, { pos.x + off.x, pos.y + off.y }, rot, 1.0f, 1.0f, 0, ZLayer::B2, -12, 101, true);
        }

        // Detalle real de GD según el estilo (usando los IDs extraídos de ids.txt)
        addDecoObj(config.accentObjID, pos, rot + ((idx % 2 == 0) ? 0.f : 90.f), 0.72f, 0.72f, 1, ZLayer::B1, 3, 102, !config.useGlow);

        if (config.useGlow) {
            // Glow radial real (1888) en el núcleo
            addDecoObj(config.radialGlowID, pos, rot, 0.85f, 0.85f, 3, ZLayer::T1, 15, 103, false);
        }

        // Caras expuestas: línea fina real + glow direccional
        auto addFace = [&](float lnx, float lny) {
            auto n = rotateVec(lnx, lny, rot);
            float faceDeg = normalToDeg(n.x, n.y);
            addDecoObj(config.lineDetailID, { pos.x + n.x * 14.f, pos.y + n.y * 14.f }, faceDeg, 1.0f, 0.85f, 2, ZLayer::T1, 10, 102, true);
            addDirectionalGlow(pos, n.x, n.y, 16.f, 1.15f, 1.5f, 103, 20);
        };

        if (!isAligned || !solidGrid.count({ gx, gy + 1 })) addFace(0.f, 1.f);
        if (!isAligned || !solidGrid.count({ gx, gy - 1 })) addFace(0.f, -1.f);
        if (!isAligned || !solidGrid.count({ gx - 1, gy })) addFace(-1.f, 0.f);
        if (!isAligned || !solidGrid.count({ gx + 1, gy })) addFace(1.f, 0.f);

        // Decoración aérea sutil fuera del corredor de trayectoria
        if (idx % 4 == 0 && (!isAligned || !solidGrid.count({ gx, ceiling ? gy + 1 : gy - 1 }))) {
            auto airPos = pos + rotateVec(0.f, ceiling ? 42.f : -42.f, rot);
            addDecoObj(config.airDecoID, airPos, rot + 45.f, 0.55f, 0.55f, 3, ZLayer::T1, 14, 103, !config.useGlow);
        }

        // Bloom ambiental suave (1888 grande)
        if (config.useGlow && idx % 4 == 0) {
            addDecoObj(config.radialGlowID, pos, 0.f, 2.8f, 2.8f, 4, ZLayer::T1, 25, 104, false);
        }
    }

    // --- 2. RAMPAS (SLOPES) CON DIRECCIÓN EXACTA ---
    for (size_t idx = 0; idx < slopes.size(); ++idx) {
        auto* sl = slopes[idx];
        auto pos = sl->getPosition();
        float rot = sl->getRotation();
        auto sz = sl->getContentSize();
        float w = (sz.width > 8.f) ? sz.width : 30.f;
        float h = (sz.height > 8.f) ? sz.height : 30.f;

        float lnx = -h, lny = w;
        if (sl->isFlipX()) lnx = -lnx;
        if (sl->isFlipY()) lny = -lny;

        auto n = rotateVec(lnx, lny, rot);
        float len = std::hypot(n.x, n.y);
        float ux = (len > 0.001f) ? (n.x / len) : 0.f;
        float uy = (len > 0.001f) ? (n.y / len) : 1.f;
        float slopeDeg = normalToDeg(ux, uy);
        float hypScale = std::hypot(w, h) / 30.f;

        applyLayering(sl, config.baseEditorLayer, ZLayer::B1, -4, !config.useGlow);
        if (sl->m_baseColor) sl->m_baseColor->m_colorID = 101;
        if (sl->m_detailColor) sl->m_detailColor->m_colorID = 102;

        addDecoObj(config.lineDetailID, pos, slopeDeg, hypScale, 0.9f, 2, ZLayer::T1, 10, 102, true);
        addDirectionalGlow(pos, ux, uy, 14.f, hypScale * 1.1f, 1.5f, 103, 18);
        decoratedCount++;
    }

    // --- 3. CONTORNOS EXISTENTES ---
    for (size_t idx = 0; idx < decoOutlines.size(); ++idx) {
        auto* dec = decoOutlines[idx];
        applyLayering(dec, config.baseEditorLayer + 2, ZLayer::T1, 10, !config.useGlow);
        if (dec->m_baseColor) dec->m_baseColor->m_colorID = 102;
        if (dec->m_detailColor) dec->m_detailColor->m_colorID = 103;
        if (config.useGlow && idx % 3 == 0) {
            addDecoObj(config.radialGlowID, dec->getPosition(), 0.f, 1.1f, 1.1f, 3, ZLayer::T1, 16, 104, false);
        }
        decoratedCount++;
    }

    // --- 4. PINCHOS Y SIERRAS (HAZARDS) ---
    for (size_t idx = 0; idx < hazards.size(); ++idx) {
        auto* spike = hazards[idx];
        auto pos = spike->getPosition();
        auto n = rotateVec(0.f, spike->isFlipY() ? -1.f : 1.f, spike->getRotation());

        applyLayering(spike, config.baseEditorLayer + 2, ZLayer::T1, 8, !config.useGlow);
        if (spike->m_baseColor) spike->m_baseColor->m_colorID = 101;
        if (spike->m_detailColor) spike->m_detailColor->m_colorID = 102;
        addDirectionalGlow(pos, n.x, n.y, 4.f, 1.2f, 1.5f, 103, 6);
        decoratedCount++;
    }

    if (decoratedCount > 0) {
        placeOrderedTriggers(editor, minX, maxX, maxY, config, createdObjs);
        editor->updateOptions();
        ui->updateButtons();
    }

    return decoratedCount;
}

int DecoratorEngine::exportTemplateToClipboard(EditorUI* ui) {
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) return 0;

    CCArray* targets = ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    std::vector<GameObject*> decoObjs;
    std::set<int> usedColorIDs = { 1000, 1001 };
    std::map<int, int> idCounts;
    std::map<int, std::map<int, int>> sectionIds;
    float sumX = 0.f, sumY = 0.f;

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj || obj->m_objectType != GameObjectType::Decoration) continue;
        decoObjs.push_back(obj);
        auto pos = obj->getPosition();
        sumX += pos.x;
        sumY += pos.y;
        idCounts[obj->m_objectID]++;

        int sec = std::max(0, static_cast<int>(std::floor(pos.x / 1800.f)));
        sectionIds[sec][obj->m_objectID]++;

        if (obj->m_baseColor) usedColorIDs.insert(obj->m_baseColor->m_colorID);
        if (obj->m_detailColor) usedColorIDs.insert(obj->m_detailColor->m_colorID);
    }

    if (decoObjs.empty()) return 0;

    float centerX = sumX / static_cast<float>(decoObjs.size());
    float centerY = sumY / static_cast<float>(decoObjs.size());

    std::string out = "=== PLANTILLA GD 2.2091 ===\n";
    out += fmt::format("NIVEL: {}\n", editor->m_level ? std::string(editor->m_level->m_levelName) : "SinNombre");
    out += fmt::format("TOTAL_DECO: {}\n", decoObjs.size());
    out += fmt::format("SECCIONES_DETECTADAS: {}\n", sectionIds.size());

    for (auto const& [sec, ids] : sectionIds) {
        out += fmt::format("  Parte {}: {} tipos de objetos\n", sec + 1, ids.size());
    }

    out += "IDS_UNICOS: ";
    for (auto const& [id, count] : idCounts) {
        out += fmt::format("{}({}), ", id, count);
    }
    out += "\nCOLORES:\n";
    if (editor->m_levelSettings && editor->m_levelSettings->m_effectManager) {
        auto* em = editor->m_levelSettings->m_effectManager;
        for (int cid : usedColorIDs) {
            if (auto* ca = em->getColorAction(cid)) {
                out += fmt::format(
                    "  C{}: rgb({},{},{}) blend={} op={:.2f}\n",
                    cid, ca->m_fromColor.r, ca->m_fromColor.g, ca->m_fromColor.b,
                    ca->m_blending ? 1 : 0, ca->m_fromOpacity
                );
            }
        }
    }

    out += "OBJETOS (id,dx,dy,rot,sx,sy,fx,fy,zl,zo,c1,c2,noglow):\n";
    size_t limit = std::min<size_t>(decoObjs.size(), 250);
    for (size_t i = 0; i < limit; ++i) {
        auto* obj = decoObjs[i];
        auto pos = obj->getPosition();
        int c1 = obj->m_baseColor ? obj->m_baseColor->m_colorID : 0;
        int c2 = obj->m_detailColor ? obj->m_detailColor->m_colorID : 0;
        out += fmt::format(
            "{},{:.1f},{:.1f},{:.1f},{:.2f},{:.2f},{},{},{},{},{},{},{}\n",
            obj->m_objectID,
            pos.x - centerX,
            pos.y - centerY,
            obj->getRotation(),
            obj->getScaleX(),
            obj->getScaleY(),
            obj->isFlipX() ? 1 : 0,
            obj->isFlipY() ? 1 : 0,
            static_cast<int>(obj->m_zLayer),
            obj->m_zOrder,
            c1, c2,
            obj->m_hasNoGlow ? 1 : 0
        );
    }
    out += "=== FIN PLANTILLA ===\n\n";

    geode::utils::clipboard::write(out);
    return static_cast<int>(decoObjs.size());
}
