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

static bool isOrthogonalRot(float rotDeg) {
    float m = std::fmod(std::abs(rotDeg), 90.f);
    return (m < 1.f || m > 89.f);
}

enum class ThemeArch {
    TechElectric,     // i n j u r y, Thinking Space II, i want ya
    HeavyIndustrial,  // Artemis 13, No Survivors, Insaction - Part 1
    CosmicAbyssal     // The Bloop 1 & 2, andromeda 1 & 2, Insaction - Part 2
};

static ThemeArch getThemeArch(int styleId) {
    switch (styleId) {
        case 0: // i n j u r y
        case 2: // Thinking Space II
        case 8: // i want ya
            return ThemeArch::TechElectric;
        case 1: // Artemis 13
        case 7: // No Survivors
        case 9: // Insaction - Part 1
            return ThemeArch::HeavyIndustrial;
        default: // The Bloop, andromeda, Insaction - Part 2
            return ThemeArch::CosmicAbyssal;
    }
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

    ThemeArch arch = getThemeArch(config.id);

    // Canales de color: 101 base oscura, 102 detalle, 103 glow medio, 104 glow ambiental suave
    setupColorChannel(editor, 1000, config.bgColor, false, 1.f);
    setupColorChannel(editor, 101, config.primaryColor, false, 1.f);
    setupColorChannel(editor, 102, config.secondaryColor, false, 1.f);
    setupColorChannel(editor, 103, config.glowColor, true, arch == ThemeArch::HeavyIndustrial ? 0.65f : 0.50f);
    setupColorChannel(editor, 104, config.glowColor, true, arch == ThemeArch::CosmicAbyssal ? 0.28f : 0.22f);

    std::vector<GameObject*> solidBlocks;
    std::vector<GameObject*> slopes;
    std::vector<GameObject*> hazards;
    std::vector<GameObject*> decoOutlines;
    std::map<int, std::pair<float, float>> sliceMinMaxY;

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();
    float refX = 0.f;
    float refY = 0.f;
    bool hasRef = false;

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
            if (!hasRef && isOrthogonalRot(obj->getRotation())) {
                refX = pos.x;
                refY = pos.y;
                hasRef = true;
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

    // Mapa exacto de celdas ocupadas (incluye bloques rotados 90, 180, 270)
    std::set<std::pair<int, int>> solidGrid;
    for (auto* obj : solidBlocks) {
        if (isOrthogonalRot(obj->getRotation())) {
            auto pos = obj->getPosition();
            int gx = static_cast<int>(std::round((pos.x - refX) / 30.f));
            int gy = static_cast<int>(std::round((pos.y - refY) / 30.f));
            solidGrid.insert({ gx, gy });
        }
    }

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
        if (d->m_detailColor) d->m_detailColor->m_colorID = cid;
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

    // --- 1. BLOQUES SÓLIDOS (CONTORNO + RELLENO POR ZONAS) ---
    int perimeterCounter = 0;
    for (size_t idx = 0; idx < solidBlocks.size(); ++idx) {
        auto* obj = solidBlocks[idx];
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool ortho = isOrthogonalRot(rot);
        int gx = static_cast<int>(std::round((pos.x - refX) / 30.f));
        int gy = static_cast<int>(std::round((pos.y - refY) / 30.f));
        bool ceiling = isCeiling(pos);

        // Bloque original al fondo y coloreado sólido
        applyLayering(obj, config.baseEditorLayer, ZLayer::B2, -8, true);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        // Relleno sólido uniforme para tapar líneas blancas de layout
        addDecoObj(211, pos, ortho ? 0.f : rot, 1.0f, 1.0f, 0, ZLayer::B2, -4, 101, true);

        // Vecinos en coordenadas de mundo (si es ortogonal)
        bool hasTop    = ortho && solidGrid.count({ gx, gy + 1 });
        bool hasBottom = ortho && solidGrid.count({ gx, gy - 1 });
        bool hasLeft   = ortho && solidGrid.count({ gx - 1, gy });
        bool hasRight  = ortho && solidGrid.count({ gx + 1, gy });
        bool isInterior = hasTop && hasBottom && hasLeft && hasRight;

        // Relieve 3D / Bevel solo en el borde exterior para no ensuciar el interior
        if (config.use3DBevel && !isInterior) {
            float bx = (!hasRight) ? 5.f : ((!hasLeft) ? -4.f : 4.f);
            float by = (!hasBottom) ? -5.f : ((!hasTop) ? 4.f : -4.f);
            addDecoObj(211, { pos.x + bx, pos.y + by }, ortho ? 0.f : rot, 1.0f, 1.0f, 0, ZLayer::B2, -12, 102, true);
        }

        // Textura interior por bloques espaciados (cero cuadrícula repetida)
        bool patternHit = ((gx & 1) == 0 && (gy & 1) == 0);
        if (isInterior) {
            if (patternHit) {
                if (arch == ThemeArch::TechElectric) {
                    addDecoObj(config.accentObjID, pos, ((gx + gy) % 4 == 0) ? 0.f : 90.f, 0.85f, 0.85f, 1, ZLayer::B1, 2, 102, true);
                } else if (arch == ThemeArch::HeavyIndustrial) {
                    addDecoObj(config.accentObjID, pos, 45.f, 0.9f, 0.9f, 1, ZLayer::B1, 2, 102, true);
                } else {
                    // CosmicAbyssal: interior más limpio con glow ambiental muy suave
                    if (config.useGlow && ((gx + gy) % 4 == 0)) {
                        addDecoObj(config.radialGlowID, pos, 0.f, 1.8f, 1.8f, 1, ZLayer::B1, 1, 104, false);
                    }
                }
            }
        } else {
            perimeterCounter++;

            // Bordes únicamente en caras que dan al aire
            auto addExposedEdge = [&](float wx, float wy) {
                float faceDeg = normalToDeg(wx, wy);
                addDecoObj(config.lineDetailID, { pos.x + wx * 14.5f, pos.y + wy * 14.5f }, faceDeg, 1.0f, 0.85f, 2, ZLayer::T1, 10, 102, true);
                if (config.useGlow) {
                    int glowCid = (arch == ThemeArch::CosmicAbyssal) ? 104 : 103;
                    float glowDepth = (arch == ThemeArch::HeavyIndustrial) ? 1.35f : 1.15f;
                    addDirectionalGlow(pos, wx, wy, 15.f, 1.05f, glowDepth, glowCid, 18);
                }
            };

            if (!ortho) {
                auto nTop = rotateVec(0.f, 1.f, rot);
                addExposedEdge(nTop.x, nTop.y);
            } else {
                if (!hasTop)    addExposedEdge(0.f, 1.f);
                if (!hasBottom) addExposedEdge(0.f, -1.f);
                if (!hasLeft)   addExposedEdge(-1.f, 0.f);
                if (!hasRight)  addExposedEdge(1.f, 0.f);

                // Conectores en esquinas exteriores reales
                auto addCornerAccent = [&](float cx, float cy) {
                    if (arch == ThemeArch::CosmicAbyssal) return;
                    addDecoObj(config.accentObjID, { pos.x + cx * 10.f, pos.y + cy * 10.f }, 45.f, 0.45f, 0.45f, 2, ZLayer::T1, 12, 102, !config.useGlow);
                };
                if (!hasTop && !hasLeft)     addCornerAccent(-1.f, 1.f);
                if (!hasTop && !hasRight)    addCornerAccent(1.f, 1.f);
                if (!hasBottom && !hasLeft)  addCornerAccent(-1.f, -1.f);
                if (!hasBottom && !hasRight) addCornerAccent(1.f, -1.f);
            }

            // Glow ambiental grande (1888) espaciado solo cada 7 bloques de perímetro
            if (config.useGlow && (perimeterCounter % 7 == 0)) {
                addDecoObj(config.radialGlowID, pos, 0.f, 2.6f, 2.6f, 4, ZLayer::T1, 22, 104, false);
            }

            // Detalle aéreo sutil lejos del camino del jugador
            bool openOuter = ortho ? (ceiling ? !hasTop : !hasBottom) : true;
            if (openOuter && (perimeterCounter % 5 == 0)) {
                float airDy = ceiling ? 46.f : -46.f;
                CCPoint airPos = ortho ? CCPoint{ pos.x, pos.y + airDy } : (pos + rotateVec(0.f, airDy, rot));
                int airGx = static_cast<int>(std::round((airPos.x - refX) / 30.f));
                int airGy = static_cast<int>(std::round((airPos.y - refY) / 30.f));
                if (!solidGrid.count({ airGx, airGy })) {
                    float airScale = (arch == ThemeArch::TechElectric) ? 0.50f : 0.60f;
                    addDecoObj(config.airDecoID, airPos, (arch == ThemeArch::TechElectric) ? 45.f : 0.f, airScale, airScale, 3, ZLayer::T1, 14, 103, !config.useGlow);
                }
            }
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

        applyLayering(sl, config.baseEditorLayer, ZLayer::B2, -4, true);
        if (sl->m_baseColor) sl->m_baseColor->m_colorID = 101;
        if (sl->m_detailColor) sl->m_detailColor->m_colorID = 102;

        addDecoObj(config.lineDetailID, pos, slopeDeg, hypScale, 0.85f, 2, ZLayer::T1, 10, 102, true);
        addDirectionalGlow(pos, ux, uy, 12.f, hypScale * 1.05f, 1.2f, 104, 18);
        decoratedCount++;
    }

    // --- 3. CONTORNOS EXISTENTES ---
    for (size_t idx = 0; idx < decoOutlines.size(); ++idx) {
        auto* dec = decoOutlines[idx];
        applyLayering(dec, config.baseEditorLayer + 2, ZLayer::T1, 10, !config.useGlow);
        if (dec->m_baseColor) dec->m_baseColor->m_colorID = 102;
        if (dec->m_detailColor) dec->m_detailColor->m_colorID = 103;
        if (config.useGlow && idx % 6 == 0) {
            addDecoObj(config.radialGlowID, dec->getPosition(), 0.f, 1.4f, 1.4f, 3, ZLayer::T1, 16, 104, false);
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
        addDirectionalGlow(pos, n.x, n.y, 4.f, 1.0f, 1.2f, 104, 6);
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
