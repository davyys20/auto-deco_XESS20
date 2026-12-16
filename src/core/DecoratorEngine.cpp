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
    setupColorChannel(editor, 104, config.glowColor, true, 0.40f);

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

    auto isCeiling = [&](CCPoint pos) {
        int slice = static_cast<int>(std::floor(pos.x / 90.f));
        auto it = sliceMinMaxY.find(slice);
        if (it == sliceMinMaxY.end()) return false;
        float midY = (it->second.first + it->second.second) * 0.5f;
        return pos.y > midY;
    };

    auto* createdObjs = CCArray::create();
    int decoratedCount = 0;

    auto addLine = [&](CCPoint center, float rotDeg, float scaleX, float scaleY, int colorID, int zOrd) {
        if (auto* line = createSafeDeco(editor, 211, center)) {
            line->setRotation(rotDeg);
            line->setScaleX(scaleX);
            line->setScaleY(scaleY);
            applyLayering(line, config.baseEditorLayer + 2, ZLayer::T1, zOrd, true);
            if (line->m_baseColor) line->m_baseColor->m_colorID = colorID;
            createdObjs->addObject(line);
            decoratedCount++;
        }
    };

    auto addDirectionalGlow = [&](CCPoint pos, float nx, float ny, float dist, float scaleX, float scaleY, int colorID, int zOrd) {
        if (!config.useGlow) return;
        float len = std::hypot(nx, ny);
        if (len < 0.001f) return;
        float ux = nx / len;
        float uy = ny / len;
        float deg = normalToDeg(ux, uy);

        if (auto* glow = createSafeDeco(editor, 503, { pos.x + ux * dist, pos.y + uy * dist })) {
            glow->setRotation(deg);
            glow->setScaleX(scaleX);
            glow->setScaleY(scaleY);
            applyLayering(glow, config.baseEditorLayer + 3, ZLayer::T1, zOrd, false);
            if (glow->m_baseColor) glow->m_baseColor->m_colorID = colorID;
            createdObjs->addObject(glow);
            decoratedCount++;
        }
    };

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
                if (idx % 2 == 0) {
                    addLine(pos, rot + 45.f, 0.78f, 0.08f, 102, 4);
                    addLine(pos, rot - 45.f, 0.78f, 0.08f, 102, 4);
                } else {
                    auto p1 = rotateVec(-6.f, 0.f, rot);
                    auto p2 = rotateVec(6.f, 0.f, rot);
                    addLine({ pos.x + p1.x, pos.y + p1.y }, rot + 90.f, 0.80f, 0.08f, 102, 4);
                    addLine({ pos.x + p2.x, pos.y + p2.y }, rot + 90.f, 0.80f, 0.08f, 102, 4);
                }
                addDirectionalGlow(pos, 0.f, 1.f, 0.f, 1.2f, 1.2f, 103, 12);
                if (ceiling && isAligned && !solidGrid.count({ gx, gy - 1 }) && idx % 3 == 0) {
                    addLine({ pos.x, pos.y - 28.f }, 90.f, 0.85f, 0.07f, 102, 3);
                }
                break;
            }
            case DecoTheme::CosmicNebula: {
                auto u = rotateVec(0.f, 9.f, rot);
                auto d = rotateVec(0.f, -9.f, rot);
                addLine({ pos.x + u.x, pos.y + u.y }, rot, 0.65f, 0.06f, 102, 4);
                addLine({ pos.x + d.x, pos.y + d.y }, rot, 0.65f, 0.06f, 102, 4);
                addDirectionalGlow(pos, 1.f, 1.f, 0.f, 1.4f, 1.4f, 103, 14);
                if (idx % 3 == 0 && !isAligned) {
                    auto starPos = pos + rotateVec(0.f, ceiling ? -38.f : 38.f, rot);
                    addLine(starPos, 0.f, 0.35f, 0.05f, 103, 15);
                    addLine(starPos, 90.f, 0.35f, 0.05f, 103, 15);
                }
                break;
            }
            case DecoTheme::NineCircles: {
                auto s1 = rotateVec(-4.f, 0.f, rot);
                auto s2 = rotateVec(4.f, 0.f, rot);
                addLine({ pos.x + s1.x, pos.y + s1.y }, rot + 45.f, 0.90f, 0.14f, 102, 4);
                addLine({ pos.x + s2.x, pos.y + s2.y }, rot + 45.f, 0.90f, 0.14f, 103, 5);
                break;
            }
            case DecoTheme::TechCyber: {
                auto c1 = rotateVec(-8.f, 8.f, rot);
                auto c2 = rotateVec(-8.f, 0.f, rot);
                auto c3 = rotateVec(8.f, -8.f, rot);
                addLine({ pos.x + c1.x, pos.y + c1.y }, rot, 0.45f, 0.07f, 102, 4);
                addLine({ pos.x + c2.x, pos.y + c2.y }, rot + 90.f, 0.45f, 0.07f, 102, 4);
                addLine({ pos.x + c3.x, pos.y + c3.y }, rot, 0.45f, 0.07f, 103, 4);
                break;
            }
            case DecoTheme::OceanWave: {
                auto w1 = rotateVec(0.f, 4.f, rot);
                auto w2 = rotateVec(0.f, -4.f, rot);
                addLine({ pos.x + w1.x, pos.y + w1.y }, rot + 15.f, 0.80f, 0.07f, 102, 4);
                addLine({ pos.x + w2.x, pos.y + w2.y }, rot + 15.f, 0.80f, 0.07f, 103, 4);
                break;
            }
            case DecoTheme::ModernClean: {
                auto m = rotateVec(0.f, 7.f, rot);
                addLine({ pos.x + m.x, pos.y + m.y }, rot, 0.55f, 0.10f, 102, 4);
                break;
            }
        }

        auto addFace = [&](float lnx, float lny) {
            auto n = rotateVec(lnx, lny, rot);
            float faceDeg = normalToDeg(n.x, n.y);
            float thick = (config.theme == DecoTheme::NineCircles) ? 0.12f : 0.08f;
            addLine({ pos.x + n.x * 14.f, pos.y + n.y * 14.f }, faceDeg, 1.0f, thick, 102, 10);
            addDirectionalGlow(pos, n.x, n.y, 18.f, 1.15f, 1.4f, 103, 20);
        };

        if (!isAligned || !solidGrid.count({ gx, gy + 1 })) addFace(0.f, 1.f);
        if (!isAligned || !solidGrid.count({ gx, gy - 1 })) addFace(0.f, -1.f);
        if (!isAligned || !solidGrid.count({ gx - 1, gy })) addFace(-1.f, 0.f);
        if (!isAligned || !solidGrid.count({ gx + 1, gy })) addFace(1.f, 0.f);

        if (config.useGlow && idx % 4 == 0) {
            addDirectionalGlow(pos, 0.f, ceiling ? -1.f : 1.f, 0.f, 2.8f, 2.8f, 104, 25);
        }
    }

    for (size_t idx = 0; idx < slopes.size(); ++idx) {
        auto* sl = slopes[idx];
        auto pos = sl->getPosition();
        float rot = sl->getRotation();

        auto sz = sl->getContentSize();
        float w = (sz.width > 8.f) ? sz.width : 30.f;
        float h = (sz.height > 8.f) ? sz.height : 30.f;

        float lnx = -h;
        float lny = w;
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

        addLine(pos, slopeDeg, hypScale, 0.09f, 102, 10);

        if (config.theme == DecoTheme::NineCircles || config.theme == DecoTheme::TechCyber) {
            addLine({ pos.x - ux * 6.f, pos.y - uy * 6.f }, slopeDeg, hypScale * 0.85f, 0.06f, 103, 8);
        }

        addDirectionalGlow(pos, ux, uy, 14.f, hypScale * 1.1f, 1.5f, 103, 18);
        decoratedCount++;
    }

    for (size_t idx = 0; idx < decoOutlines.size(); ++idx) {
        auto* dec = decoOutlines[idx];
        applyLayering(dec, config.baseEditorLayer + 2, ZLayer::T1, 10, !config.useGlow);
        if (dec->m_baseColor) dec->m_baseColor->m_colorID = 102;
        if (dec->m_detailColor) dec->m_detailColor->m_colorID = 103;
        if (config.useGlow && idx % 2 == 0) {
            auto n = rotateVec(0.f, 1.f, dec->getRotation());
            addDirectionalGlow(dec->getPosition(), n.x, n.y, 0.f, 1.2f, 1.2f, 104, 16);
        }
        decoratedCount++;
    }

    for (size_t idx = 0; idx < hazards.size(); ++idx) {
        auto* spike = hazards[idx];
        auto pos = spike->getPosition();
        float rot = spike->getRotation();
        auto n = rotateVec(0.f, spike->isFlipY() ? -1.f : 1.f, rot);

        applyLayering(spike, config.baseEditorLayer + 2, ZLayer::T1, 8, !config.useGlow);
        if (spike->m_baseColor) spike->m_baseColor->m_colorID = 101;
        if (spike->m_detailColor) spike->m_detailColor->m_colorID = 102;
        addDirectionalGlow(pos, n.x, n.y, 4.f, 1.3f, 1.5f, 103, 6);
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
    float sumX = 0.f, sumY = 0.f;

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
        if (obj->m_objectType != GameObjectType::Decoration) continue;

        decoObjs.push_back(obj);
        auto pos = obj->getPosition();
        sumX += pos.x;
        sumY += pos.y;
        idCounts[obj->m_objectID]++;

        if (obj->m_baseColor) usedColorIDs.insert(obj->m_baseColor->m_colorID);
        if (obj->m_detailColor) usedColorIDs.insert(obj->m_detailColor->m_colorID);
    }

    if (decoObjs.empty()) return 0;

    float centerX = sumX / static_cast<float>(decoObjs.size());
    float centerY = sumY / static_cast<float>(decoObjs.size());

    std::string out = "=== PLANTILLA GD 2.2091 ===\n";
    out += fmt::format("NIVEL: {}\n", editor->m_level ? std::string(editor->m_level->m_levelName) : "SinNombre");
    out += fmt::format("TOTAL_DECO: {}\n", decoObjs.size());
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
