#include "DecoratorEngine.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <utility>

using namespace geode::prelude;

static std::vector<SavedPrefab> s_prefabs;
static bool s_prefabsLoaded = false;

static std::filesystem::path getPrefabsFilePath() {
    std::filesystem::path dir(Mod::get()->getSaveDir().string());
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir / "prefabs_v1.dat";
}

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

void DecoratorEngine::loadPrefabsIfNeeded() {
    if (s_prefabsLoaded) return;
    s_prefabsLoaded = true;
    s_prefabs.clear();

    auto path = getPrefabsFilePath();
    std::ifstream in(path);
    if (!in.is_open()) return;

    std::string line;
    SavedPrefab current;
    bool inPrefab = false;

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (line.rfind("PREFAB|", 0) == 0) {
            current = SavedPrefab();
            inPrefab = true;
            std::stringstream ss(line.substr(7));
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 12) {
                current.name = parts[0];
                current.width = std::stof(parts[1]);
                current.height = std::stof(parts[2]);
                current.previewColor1 = { (GLubyte)std::stoi(parts[3]), (GLubyte)std::stoi(parts[4]), (GLubyte)std::stoi(parts[5]) };
                current.previewColor2 = { (GLubyte)std::stoi(parts[6]), (GLubyte)std::stoi(parts[7]), (GLubyte)std::stoi(parts[8]) };
                current.previewGlow   = { (GLubyte)std::stoi(parts[9]), (GLubyte)std::stoi(parts[10]), (GLubyte)std::stoi(parts[11]) };
            }
        } else if (line.rfind("COL|", 0) == 0 && inPrefab) {
            std::stringstream ss(line.substr(4));
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 6) {
                PrefabColorData c;
                c.channelID = std::stoi(parts[0]);
                c.color = { (GLubyte)std::stoi(parts[1]), (GLubyte)std::stoi(parts[2]), (GLubyte)std::stoi(parts[3]) };
                c.blending = (std::stoi(parts[4]) != 0);
                c.opacity = std::stof(parts[5]);
                current.colors.push_back(c);
            }
        } else if (line.rfind("OBJ|", 0) == 0 && inPrefab) {
            std::stringstream ss(line.substr(4));
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 13) {
                PrefabObjData o;
                o.objectID = std::stoi(parts[0]);
                o.dx = std::stof(parts[1]);
                o.dy = std::stof(parts[2]);
                o.rot = std::stof(parts[3]);
                o.scaleX = std::stof(parts[4]);
                o.scaleY = std::stof(parts[5]);
                o.flipX = (std::stoi(parts[6]) != 0);
                o.flipY = (std::stoi(parts[7]) != 0);
                o.zLayer = std::stoi(parts[8]);
                o.zOrder = std::stoi(parts[9]);
                o.color1 = std::stoi(parts[10]);
                o.color2 = std::stoi(parts[11]);
                o.noGlow = (std::stoi(parts[12]) != 0);
                current.objects.push_back(o);
            }
        } else if (line == "END_PREFAB" && inPrefab) {
            if (!current.objects.empty()) {
                s_prefabs.push_back(std::move(current));
            }
            inPrefab = false;
        }
    }
}

void DecoratorEngine::savePrefabsToDisk() {
    auto path = getPrefabsFilePath();
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) return;

    for (auto const& p : s_prefabs) {
        std::string safeName = p.name;
        std::replace(safeName.begin(), safeName.end(), '|', '-');
        std::replace(safeName.begin(), safeName.end(), '\n', ' ');

        out << fmt::format(
            "PREFAB|{}|{:.1f}|{:.1f}|{}|{}|{}|{}|{}|{}|{}|{}|{}\n",
            safeName, p.width, p.height,
            p.previewColor1.r, p.previewColor1.g, p.previewColor1.b,
            p.previewColor2.r, p.previewColor2.g, p.previewColor2.b,
            p.previewGlow.r, p.previewGlow.g, p.previewGlow.b
        );
        for (auto const& c : p.colors) {
            out << fmt::format(
                "COL|{}|{}|{}|{}|{}|{:.2f}\n",
                c.channelID, c.color.r, c.color.g, c.color.b,
                c.blending ? 1 : 0, c.opacity
            );
        }
        for (auto const& o : p.objects) {
            out << fmt::format(
                "OBJ|{}|{:.2f}|{:.2f}|{:.1f}|{:.2f}|{:.2f}|{}|{}|{}|{}|{}|{}|{}\n",
                o.objectID, o.dx, o.dy, o.rot, o.scaleX, o.scaleY,
                o.flipX ? 1 : 0, o.flipY ? 1 : 0,
                o.zLayer, o.zOrder, o.color1, o.color2, o.noGlow ? 1 : 0
            );
        }
        out << "END_PREFAB\n";
    }
}

std::vector<SavedPrefab> const& DecoratorEngine::getSavedPrefabs() {
    loadPrefabsIfNeeded();
    return s_prefabs;
}

bool DecoratorEngine::deletePrefab(int prefabIndex) {
    loadPrefabsIfNeeded();
    if (prefabIndex < 0 || prefabIndex >= static_cast<int>(s_prefabs.size())) return false;
    s_prefabs.erase(s_prefabs.begin() + prefabIndex);
    savePrefabsToDisk();
    return true;
}

int DecoratorEngine::capturePrefabFromSelection(EditorUI* ui) {
    loadPrefabsIfNeeded();
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) return 0;

    CCArray* targets = ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    std::vector<GameObject*> decoObjs;
    std::set<int> usedColorIDs = { 1000, 1001 };

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float minY = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::lowest();

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj || obj->m_objectType != GameObjectType::Decoration) continue;
        decoObjs.push_back(obj);
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxX = std::max(maxX, pos.x);
        minY = std::min(minY, pos.y);
        maxY = std::max(maxY, pos.y);
        if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0) usedColorIDs.insert(obj->m_baseColor->m_colorID);
        if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0) usedColorIDs.insert(obj->m_detailColor->m_colorID);
    }

    if (decoObjs.empty()) return 0;

    float centerX = (minX + maxX) * 0.5f;
    float centerY = (minY + maxY) * 0.5f;

    SavedPrefab prefab;
    prefab.width = std::max(30.f, (maxX - minX) + 30.f);
    prefab.height = std::max(30.f, (maxY - minY) + 30.f);

    std::string baseName = (editor->m_level && !std::string(editor->m_level->m_levelName).empty())
        ? std::string(editor->m_level->m_levelName)
        : "Estructura";

    int num = 1;
    for (auto const& existing : s_prefabs) {
        if (existing.name.rfind(baseName + " #", 0) == 0) num++;
    }
    prefab.name = fmt::format("{} #{}", baseName, num);

    bool gotC1 = false, gotC2 = false, gotGlow = false;
    if (editor->m_levelSettings && editor->m_levelSettings->m_effectManager) {
        auto* em = editor->m_levelSettings->m_effectManager;
        for (int cid : usedColorIDs) {
            if (auto* ca = em->getColorAction(cid)) {
                PrefabColorData pcd;
                pcd.channelID = cid;
                pcd.color = ca->m_fromColor;
                pcd.blending = ca->m_blending;
                pcd.opacity = ca->m_fromOpacity;
                prefab.colors.push_back(pcd);

                if (cid != 1000 && cid != 1001) {
                    if (ca->m_blending && !gotGlow) {
                        prefab.previewGlow = ca->m_fromColor;
                        gotGlow = true;
                    } else if (!gotC1) {
                        prefab.previewColor1 = ca->m_fromColor;
                        gotC1 = true;
                    } else if (!gotC2) {
                        prefab.previewColor2 = ca->m_fromColor;
                        gotC2 = true;
                    }
                }
            }
        }
    }

    size_t limit = std::min<size_t>(decoObjs.size(), 1500);
    for (size_t i = 0; i < limit; ++i) {
        auto* obj = decoObjs[i];
        auto pos = obj->getPosition();
        PrefabObjData o;
        o.objectID = obj->m_objectID;
        o.dx = pos.x - centerX;
        o.dy = pos.y - centerY;
        o.rot = obj->getRotation();
        o.scaleX = obj->getScaleX();
        o.scaleY = obj->getScaleY();
        o.flipX = obj->isFlipX();
        o.flipY = obj->isFlipY();
        o.zLayer = static_cast<int>(obj->m_zLayer);
        o.zOrder = obj->m_zOrder;
        o.color1 = obj->m_baseColor ? obj->m_baseColor->m_colorID : 0;
        o.color2 = obj->m_detailColor ? obj->m_detailColor->m_colorID : 0;
        o.noGlow = obj->m_hasNoGlow;
        prefab.objects.push_back(o);
    }

    s_prefabs.push_back(prefab);
    savePrefabsToDisk();
    return static_cast<int>(prefab.objects.size());
}

int DecoratorEngine::stampPrefab(EditorUI* ui, int prefabIndex, StyleConfig const& options) {
    loadPrefabsIfNeeded();
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) return 0;
    if (prefabIndex < 0 || prefabIndex >= static_cast<int>(s_prefabs.size())) return 0;

    auto const& prefab = s_prefabs[prefabIndex];
    if (prefab.objects.empty()) return 0;

    CCArray* targets = options.decorateWholeLevel ? editor->m_objects : ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    // Canal 241 = invisible (opacidad 0) para ocultar los bloques base del layout sin quitarles hitbox
    setupColorChannel(editor, 241, { 0, 0, 0 }, false, 0.f);

    std::map<int, int> colorMap;
    int nextChannel = 201;
    ccColor3B bgCol = { 0, 0, 0 };
    bool hasBg = false;

    for (auto const& c : prefab.colors) {
        if (c.channelID == 1000) {
            bgCol = c.color;
            hasBg = true;
            if (options.generateTriggers) {
                setupColorChannel(editor, 1000, c.color, false, 1.f);
            }
            continue;
        }
        if (c.channelID >= 1001) {
            colorMap[c.channelID] = c.channelID;
            continue;
        }
        if (nextChannel <= 240) {
            int mapped = nextChannel++;
            colorMap[c.channelID] = mapped;
            setupColorChannel(editor, mapped, c.color, c.blending, c.opacity);
        }
    }

    std::vector<GameObject*> solidBlocks;
    std::vector<GameObject*> slopes;
    std::vector<GameObject*> hazards;

    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();
    float refX = 0.f, refY = 0.f;
    bool hasRef = false;

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxX = std::max(maxX, pos.x);
        maxY = std::max(maxY, pos.y);

        if (obj->m_objectType == GameObjectType::Solid) {
            if (!hasRef) {
                refX = pos.x;
                refY = pos.y;
                hasRef = true;
            }
            solidBlocks.push_back(obj);
        } else if (obj->m_objectType == GameObjectType::Slope) {
            slopes.push_back(obj);
        } else if (obj->m_objectType == GameObjectType::Hazard) {
            hazards.push_back(obj);
        }
    }

    if (solidBlocks.empty() && slopes.empty() && hazards.empty()) return 0;

    struct Island {
        float minX, maxX, minY, maxY;
        std::set<std::pair<int, int>> cells;
    };

    std::map<std::pair<int, int>, GameObject*> gridMap;
    for (auto* b : solidBlocks) {
        auto pos = b->getPosition();
        int gx = static_cast<int>(std::round((pos.x - refX) / 30.f));
        int gy = static_cast<int>(std::round((pos.y - refY) / 30.f));
        gridMap[{ gx, gy }] = b;
    }

    std::set<std::pair<int, int>> visited;
    std::vector<Island> islands;

    for (auto const& [cell, obj] : gridMap) {
        if (visited.count(cell)) continue;
        Island isl;
        isl.minX = isl.minY = std::numeric_limits<float>::max();
        isl.maxX = isl.maxY = std::numeric_limits<float>::lowest();

        std::queue<std::pair<int, int>> q;
        q.push(cell);
        visited.insert(cell);

        while (!q.empty()) {
            auto cur = q.front();
            q.pop();
            isl.cells.insert(cur);
            auto p = gridMap[cur]->getPosition();
            isl.minX = std::min(isl.minX, p.x - 15.f);
            isl.maxX = std::max(isl.maxX, p.x + 15.f);
            isl.minY = std::min(isl.minY, p.y - 15.f);
            isl.maxY = std::max(isl.maxY, p.y + 15.f);

            // Hace invisible el bloque base del layout manteniendo su hitbox sólida
            applyLayering(gridMap[cur], options.baseEditorLayer, ZLayer::B2, -15, true);
            if (gridMap[cur]->m_baseColor) gridMap[cur]->m_baseColor->m_colorID = 241;
            if (gridMap[cur]->m_detailColor) gridMap[cur]->m_detailColor->m_colorID = 241;

            const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
            for (auto const& d : dirs) {
                std::pair<int, int> nxt = { cur.first + d[0], cur.second + d[1] };
                if (gridMap.count(nxt) && !visited.count(nxt)) {
                    visited.insert(nxt);
                    q.push(nxt);
                }
            }
        }
        islands.push_back(std::move(isl));
    }

    auto* createdObjs = CCArray::create();
    int spawnedCount = 0;

    float stepX = std::max(60.f, prefab.width);
    float stepY = std::max(60.f, prefab.height);

    for (auto const& isl : islands) {
        float islW = isl.maxX - isl.minX;
        float islH = isl.maxY - isl.minY;
        float islCX = (isl.minX + isl.maxX) * 0.5f;
        float islCY = (isl.minY + isl.maxY) * 0.5f;

        int tilesX = std::max(1, static_cast<int>(std::ceil(islW / stepX)));
        int tilesY = std::max(1, static_cast<int>(std::ceil(islH / stepY)));

        float startX = (tilesX == 1) ? islCX : (isl.minX + stepX * 0.5f);
        float startY = (tilesY == 1) ? islCY : (isl.minY + stepY * 0.5f);

        for (int tx = 0; tx < tilesX; ++tx) {
            for (int ty = 0; ty < tilesY; ++ty) {
                float tileCX = startX + tx * stepX;
                float tileCY = startY + ty * stepY;
                bool mirrorX = (tx % 2 == 1);

                for (auto const& po : prefab.objects) {
                    float dx = mirrorX ? -po.dx : po.dx;
                    float dy = po.dy;
                    CCPoint spawnPos = { tileCX + dx, tileCY + dy };

                    int sgx = static_cast<int>(std::round((spawnPos.x - refX) / 30.f));
                    int sgy = static_cast<int>(std::round((spawnPos.y - refY) / 30.f));
                    bool insideBlock = isl.cells.count({ sgx, sgy }) > 0;
                    if (!insideBlock) {
                        bool nearEdge = false;
                        for (int ox = -1; ox <= 1 && !nearEdge; ++ox) {
                            for (int oy = -1; oy <= 1 && !nearEdge; ++oy) {
                                if (isl.cells.count({ sgx + ox, sgy + oy })) {
                                    float bx = refX + (sgx + ox) * 30.f;
                                    float by = refY + (sgy + oy) * 30.f;
                                    if (std::abs(spawnPos.x - bx) <= 22.f && std::abs(spawnPos.y - by) <= 22.f) {
                                        nearEdge = true;
                                    }
                                }
                            }
                        }
                        if (!nearEdge) continue;
                    }

                    auto* d = createSafeDeco(editor, po.objectID, spawnPos);
                    if (!d) continue;

                    d->setRotation(mirrorX ? -po.rot : po.rot);
                    d->setScaleX(po.scaleX);
                    d->setScaleY(po.scaleY);
                    d->setFlipX(mirrorX ? !po.flipX : po.flipX);
                    d->setFlipY(po.flipY);

                    bool noGlow = !options.useGlow ? true : po.noGlow;
                    applyLayering(d, options.baseEditorLayer + 1, static_cast<ZLayer>(po.zLayer), po.zOrder, noGlow);

                    if (d->m_baseColor && po.color1 > 0) {
                        d->m_baseColor->m_colorID = colorMap.count(po.color1) ? colorMap[po.color1] : po.color1;
                    }
                    if (d->m_detailColor && po.color2 > 0) {
                        d->m_detailColor->m_colorID = colorMap.count(po.color2) ? colorMap[po.color2] : po.color2;
                    }

                    createdObjs->addObject(d);
                    spawnedCount++;
                }
            }
        }
    }

    int mainChan = colorMap.count(1) ? colorMap[1] : 201;
    int secChan = colorMap.count(2) ? colorMap[2] : mainChan;
    for (auto* sl : slopes) {
        applyLayering(sl, options.baseEditorLayer, ZLayer::B2, -4, !options.useGlow);
        if (sl->m_baseColor) sl->m_baseColor->m_colorID = mainChan;
        if (sl->m_detailColor) sl->m_detailColor->m_colorID = secChan;
        spawnedCount++;
    }
    for (auto* hz : hazards) {
        applyLayering(hz, options.baseEditorLayer + 2, ZLayer::T1, 8, !options.useGlow);
        if (hz->m_baseColor) hz->m_baseColor->m_colorID = mainChan;
        if (hz->m_detailColor) hz->m_detailColor->m_colorID = secChan;
        spawnedCount++;
    }

    if (options.generateTriggers && hasBg && spawnedCount > 0) {
        float triggerX = std::max(0.f, minX - 30.f);
        if (auto* bg = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, maxY + 150.f }, false))) {
            bg->m_triggerTargetColor = bgCol;
            bg->m_targetGroupID = 1000;
            bg->m_duration = 0.35f;
            applyLayering(bg, options.baseEditorLayer + 5, ZLayer::T1, 1, true);
        }
    }

    if (spawnedCount > 0) {
        editor->updateOptions();
        ui->updateButtons();
    }
    return spawnedCount;
}

enum class ThemeArch {
    TechElectric,
    HeavyIndustrial,
    CosmicAbyssal
};

static ThemeArch getThemeArch(int styleId) {
    switch (styleId) {
        case 0:
        case 2:
        case 8:
            return ThemeArch::TechElectric;
        case 1:
        case 7:
        case 9:
            return ThemeArch::HeavyIndustrial;
        default:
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

    int perimeterCounter = 0;
    for (size_t idx = 0; idx < solidBlocks.size(); ++idx) {
        auto* obj = solidBlocks[idx];
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool ortho = isOrthogonalRot(rot);
        int gx = static_cast<int>(std::round((pos.x - refX) / 30.f));
        int gy = static_cast<int>(std::round((pos.y - refY) / 30.f));
        bool ceiling = isCeiling(pos);

        applyLayering(obj, config.baseEditorLayer, ZLayer::B2, -8, true);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        addDecoObj(211, pos, ortho ? 0.f : rot, 1.0f, 1.0f, 0, ZLayer::B2, -4, 101, true);

        bool hasTop    = ortho && solidGrid.count({ gx, gy + 1 });
        bool hasBottom = ortho && solidGrid.count({ gx, gy - 1 });
        bool hasLeft   = ortho && solidGrid.count({ gx - 1, gy });
        bool hasRight  = ortho && solidGrid.count({ gx + 1, gy });
        bool isInterior = hasTop && hasBottom && hasLeft && hasRight;

        if (config.use3DBevel && !isInterior) {
            float bx = (!hasRight) ? 5.f : ((!hasLeft) ? -4.f : 4.f);
            float by = (!hasBottom) ? -5.f : ((!hasTop) ? 4.f : -4.f);
            addDecoObj(211, { pos.x + bx, pos.y + by }, ortho ? 0.f : rot, 1.0f, 1.0f, 0, ZLayer::B2, -12, 102, true);
        }

        bool patternHit = ((gx & 1) == 0 && (gy & 1) == 0);
        if (isInterior) {
            if (patternHit) {
                if (arch == ThemeArch::TechElectric) {
                    addDecoObj(config.accentObjID, pos, ((gx + gy) % 4 == 0) ? 0.f : 90.f, 0.85f, 0.85f, 1, ZLayer::B1, 2, 102, true);
                } else if (arch == ThemeArch::HeavyIndustrial) {
                    addDecoObj(config.accentObjID, pos, 45.f, 0.9f, 0.9f, 1, ZLayer::B1, 2, 102, true);
                } else {
                    if (config.useGlow && ((gx + gy) % 4 == 0)) {
                        addDecoObj(config.radialGlowID, pos, 0.f, 1.8f, 1.8f, 1, ZLayer::B1, 1, 104, false);
                    }
                }
            }
        } else {
            perimeterCounter++;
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

                auto addCornerAccent = [&](float cx, float cy) {
                    if (arch == ThemeArch::CosmicAbyssal) return;
                    addDecoObj(config.accentObjID, { pos.x + cx * 10.f, pos.y + cy * 10.f }, 45.f, 0.45f, 0.45f, 2, ZLayer::T1, 12, 102, !config.useGlow);
                };
                if (!hasTop && !hasLeft)     addCornerAccent(-1.f, 1.f);
                if (!hasTop && !hasRight)    addCornerAccent(1.f, 1.f);
                if (!hasBottom && !hasLeft)  addCornerAccent(-1.f, -1.f);
                if (!hasBottom && !hasRight) addCornerAccent(1.f, -1.f);
            }

            if (config.useGlow && (perimeterCounter % 7 == 0)) {
                addDecoObj(config.radialGlowID, pos, 0.f, 2.6f, 2.6f, 4, ZLayer::T1, 22, 104, false);
            }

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
