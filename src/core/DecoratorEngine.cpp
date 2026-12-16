#include "DecoratorEngine.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <utility>

using namespace geode::prelude;

static DecoModule s_modules[3];
static bool s_modulesLoaded = false;

static std::filesystem::path getModulesFilePath() {
    std::filesystem::path dir(Mod::get()->getSaveDir().string());
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir / "modules_v1.dat";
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

static bool isOrthogonalRot(float rotDeg) {
    float m = std::fmod(std::abs(rotDeg), 90.f);
    return (m < 1.f || m > 89.f);
}

// ============================================================================
// MODO 1: IMAGE2GD (Conversión geométrica de PNG/JPG a objetos reales de GD)
// ============================================================================
int DecoratorEngine::convertImageToGD(
    EditorUI* ui,
    int maxObjects,
    float targetBlocksWidth,
    bool ignoreBlackBg,
    bool addGlowPass,
    std::string& outError
) {
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) {
        outError = "No estas dentro del editor.";
        return 0;
    }

    std::string imgPath = Mod::get()->getSettingValue<asp::fs::Path>("reference-image").string();
    if (imgPath.empty()) {
        outError = "Primero elige una imagen en 'Elegir Imagen'.";
        return 0;
    }

    auto* img = new CCImage();
    if (!img->initWithImageFile(imgPath.c_str())) {
        img->release();
        outError = "No se pudo abrir la imagen (usa PNG o JPG valido).";
        return 0;
    }

    int origW = img->getWidth();
    int origH = img->getHeight();
    unsigned char* raw = img->getData();
    bool hasAlpha = img->hasAlpha();

    if (!raw || origW <= 0 || origH <= 0) {
        img->release();
        outError = "La imagen esta vacia o corrupta.";
        return 0;
    }

    // Re-muestreo a grilla interna rapida (max 72px de ancho)
    int gridW = std::min(72, origW);
    int gridH = std::max(1, static_cast<int>(std::round(static_cast<float>(gridW) * origH / origW)));
    if (gridH > 72) {
        gridH = 72;
        gridW = std::max(1, static_cast<int>(std::round(static_cast<float>(gridH) * origW / origH)));
    }

    struct Pix { uint8_t r, g, b, a; };
    std::vector<Pix> target(gridW * gridH);
    std::vector<Pix> canvas(gridW * gridH, { 0, 0, 0, 0 });
    int bpp = hasAlpha ? 4 : 3;

    for (int y = 0; y < gridH; ++y) {
        int sy = std::clamp(static_cast<int>((static_cast<float>(y) / gridH) * origH), 0, origH - 1);
        for (int x = 0; x < gridW; ++x) {
            int sx = std::clamp(static_cast<int>((static_cast<float>(x) / gridW) * origW), 0, origW - 1);
            int idx = (sy * origW + sx) * bpp;
            uint8_t r = raw[idx];
            uint8_t g = raw[idx + 1];
            uint8_t b = raw[idx + 2];
            uint8_t a = hasAlpha ? raw[idx + 3] : 255;

            if (ignoreBlackBg && r < 22 && g < 22 && b < 22) a = 0;
            target[y * gridW + x] = { r, g, b, a };
        }
    }
    img->release();

    // Centro donde colocar el arte (centro de seleccion o centro de pantalla en el editor)
    CCPoint originPos = { 300.f, 150.f };
    if (CCArray* sel = ui->getSelectedObjects(); sel && sel->count() > 0) {
        float sx = 0.f, sy = 0.f;
        int n = 0;
        for (auto* o : CCArrayExt<GameObject*>(sel)) {
            if (!o) continue;
            sx += o->getPositionX();
            sy += o->getPositionY();
            n++;
        }
        if (n > 0) originPos = { sx / n, sy / n };
    } else if (editor->m_objectLayer) {
        auto win = CCDirector::sharedDirector()->getWinSize();
        originPos = editor->m_objectLayer->convertToNodeSpace({ win.width * 0.5f, win.height * 0.5f });
    }

    // Cuantizar paleta de la imagen a 48 canales reales (201..248)
    struct PaletteEntry { uint8_t r, g, b; int channel; };
    std::vector<PaletteEntry> palette;

    auto getOrAllocChannel = [&](uint8_t r, uint8_t g, uint8_t b) -> int {
        int bestIdx = -1;
        int bestDist = 999999;
        for (size_t i = 0; i < palette.size(); ++i) {
            int dr = int(r) - palette[i].r;
            int dg = int(g) - palette[i].g;
            int db = int(b) - palette[i].b;
            int d = dr * dr + dg * dg + db * db;
            if (d < bestDist) {
                bestDist = d;
                bestIdx = static_cast<int>(i);
            }
        }
        if (bestIdx >= 0 && (bestDist < 900 || palette.size() >= 48)) {
            return palette[bestIdx].channel;
        }
        int ch = 201 + static_cast<int>(palette.size());
        palette.push_back({ r, g, b, ch });
        setupColorChannel(editor, ch, { r, g, b }, false, 1.f);
        return ch;
    };

    // Algoritmo greedy de figuras rotadas (rectangulos 211 + glows 1888)
    std::mt19937 rng(1337);
    std::uniform_int_distribution<int> distX(0, gridW - 1);
    std::uniform_int_distribution<int> distY(0, gridH - 1);
    std::uniform_real_distribution<float> distAngle(-90.f, 90.f);
    std::uniform_real_distribution<float> distSize(1.5f, std::max(4.f, gridW * 0.28f));

    float worldW = targetBlocksWidth * 30.f;
    float worldH = worldW * (static_cast<float>(gridH) / gridW);
    float pixToWorldX = worldW / gridW;
    float pixToWorldY = worldH / gridH;

    int spawned = 0;
    int budget = std::clamp(maxObjects, 40, 900);

    for (int iter = 0; iter < budget; ++iter) {
        // Busca un punto donde todavia haya diferencia grande con la imagen objetivo
        int bestSeedX = -1, bestSeedY = -1;
        int maxErr = -1;
        for (int tries = 0; tries < 28; ++tries) {
            int tx = distX(rng);
            int ty = distY(rng);
            auto const& tp = target[ty * gridW + tx];
            if (tp.a < 45) continue;
            auto const& cp = canvas[ty * gridW + tx];
            int err = std::abs(int(tp.r) - cp.r) + std::abs(int(tp.g) - cp.g) + std::abs(int(tp.b) - cp.b) + (cp.a == 0 ? 300 : 0);
            if (err > maxErr) {
                maxErr = err;
                bestSeedX = tx;
                bestSeedY = ty;
            }
        }
        if (bestSeedX < 0 || maxErr < 35) break;

        // Probar varias cajas rotadas alrededor del punto con mayor error
        float bestScore = -1.f;
        float bestCx = float(bestSeedX), bestCy = float(bestSeedY);
        float bestW = 2.f, bestH = 2.f, bestRot = 0.f;
        Pix bestCol = target[bestSeedY * gridW + bestSeedX];

        for (int cTry = 0; cTry < 18; ++cTry) {
            float rw = distSize(rng) * (iter > budget / 2 ? 0.55f : 1.0f);
            float rh = distSize(rng) * (iter > budget / 2 ? 0.55f : 1.0f);
            rw = std::max(1.1f, rw);
            rh = std::max(1.1f, rh);
            float rot = distAngle(rng);
            float rad = CC_DEGREES_TO_RADIANS(rot);
            float cosA = std::cos(rad), sinA = std::sin(rad);

            int minPX = std::max(0, static_cast<int>(bestSeedX - std::max(rw, rh)));
            int maxPX = std::min(gridW - 1, static_cast<int>(bestSeedX + std::max(rw, rh)));
            int minPY = std::max(0, static_cast<int>(bestSeedY - std::max(rw, rh)));
            int maxPY = std::min(gridH - 1, static_cast<int>(bestSeedY + std::max(rw, rh)));

            long sumR = 0, sumG = 0, sumB = 0, cnt = 0;
            for (int py = minPY; py <= maxPY; ++py) {
                for (int px = minPX; px <= maxPX; ++px) {
                    float dx = px - bestSeedX;
                    float dy = py - bestSeedY;
                    float lx = dx * cosA + dy * sinA;
                    float ly = -dx * sinA + dy * cosA;
                    if (std::abs(lx) <= rw * 0.5f && std::abs(ly) <= rh * 0.5f) {
                        auto const& tp = target[py * gridW + px];
                        if (tp.a >= 45) {
                            sumR += tp.r; sumG += tp.g; sumB += tp.b; cnt++;
                        }
                    }
                }
            }
            if (cnt == 0) continue;

            Pix avgCol = {
                static_cast<uint8_t>(sumR / cnt),
                static_cast<uint8_t>(sumG / cnt),
                static_cast<uint8_t>(sumB / cnt),
                255
            };

            float gain = 0.f;
            for (int py = minPY; py <= maxPY; ++py) {
                for (int px = minPX; px <= maxPX; ++px) {
                    float dx = px - bestSeedX;
                    float dy = py - bestSeedY;
                    float lx = dx * cosA + dy * sinA;
                    float ly = -dx * sinA + dy * cosA;
                    if (std::abs(lx) <= rw * 0.5f && std::abs(ly) <= rh * 0.5f) {
                        auto const& tp = target[py * gridW + px];
                        auto const& cp = canvas[py * gridW + px];
                        if (tp.a < 45) {
                            gain -= 120.f; // penaliza salirse de la silueta transparente
                        } else {
                            int before = std::abs(int(tp.r) - cp.r) + std::abs(int(tp.g) - cp.g) + std::abs(int(tp.b) - cp.b) + (cp.a == 0 ? 255 : 0);
                            int after = std::abs(int(tp.r) - avgCol.r) + std::abs(int(tp.g) - avgCol.g) + std::abs(int(tp.b) - avgCol.b);
                            gain += float(before - after);
                        }
                    }
                }
            }

            if (gain > bestScore) {
                bestScore = gain;
                bestCx = float(bestSeedX);
                bestCy = float(bestSeedY);
                bestW = rw;
                bestH = rh;
                bestRot = rot;
                bestCol = avgCol;
            }
        }

        if (bestScore <= 0.f) continue;

        // Pintar en canvas interno
        float rad = CC_DEGREES_TO_RADIANS(bestRot);
        float cosA = std::cos(rad), sinA = std::sin(rad);
        int minPX = std::max(0, static_cast<int>(bestCx - std::max(bestW, bestH)));
        int maxPX = std::min(gridW - 1, static_cast<int>(bestCx + std::max(bestW, bestH)));
        int minPY = std::max(0, static_cast<int>(bestCy - std::max(bestW, bestH)));
        int maxPY = std::min(gridH - 1, static_cast<int>(bestCy + std::max(bestW, bestH)));

        for (int py = minPY; py <= maxPY; ++py) {
            for (int px = minPX; px <= maxPX; ++px) {
                float dx = px - bestCx;
                float dy = py - bestCy;
                float lx = dx * cosA + dy * sinA;
                float ly = -dx * sinA + dy * cosA;
                if (std::abs(lx) <= bestW * 0.5f && std::abs(ly) <= bestH * 0.5f && target[py * gridW + px].a >= 45) {
                    canvas[py * gridW + px] = bestCol;
                }
            }
        }

        // Convertir a coordenadas de GD (en Cocos Y crece hacia arriba, en imagen hacia abajo)
        float wx = originPos.x + (bestCx - gridW * 0.5f) * pixToWorldX;
        float wy = originPos.y + ((gridH * 0.5f) - bestCy) * pixToWorldY;
        float sx = std::max(0.08f, (bestW * pixToWorldX) / 30.f);
        float sy = std::max(0.08f, (bestH * pixToWorldY) / 30.f);

        int ch = getOrAllocChannel(bestCol.r, bestCol.g, bestCol.b);
        bool useGlowObj = addGlowPass && (iter % 5 == 0) && (sx > 0.35f || sy > 0.35f);
        int objID = useGlowObj ? 1888 : 211;

        if (auto* d = createSafeDeco(editor, objID, { wx, wy })) {
            d->setRotation(-bestRot);
            d->setScaleX(useGlowObj ? sx * 1.15f : sx);
            d->setScaleY(useGlowObj ? sy * 1.15f : sy);
            applyLayering(d, 3, ZLayer::T1, iter - 500, !useGlowObj);
            if (d->m_baseColor) d->m_baseColor->m_colorID = ch;
            if (d->m_detailColor) d->m_detailColor->m_colorID = ch;
            spawned++;
        }
    }

    if (spawned > 0) {
        editor->updateOptions();
        ui->updateButtons();
    } else {
        outError = "No se generaron objetos (prueba desactivar 'Ignorar Fondo Negro').";
    }
    return spawned;
}

// ============================================================================
// MODO 2: DECORADOR POR MÓDULOS REALES (0: Relleno, 1: Borde, 2: Adorno)
// ============================================================================
void DecoratorEngine::loadModulesIfNeeded() {
    if (s_modulesLoaded) return;
    s_modulesLoaded = true;

    auto path = getModulesFilePath();
    std::ifstream in(path);
    if (!in.is_open()) return;

    std::string line;
    int curSlot = -1;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (line.rfind("MOD|", 0) == 0) {
            std::stringstream ss(line.substr(4));
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 2) {
                curSlot = std::stoi(parts[0]);
                if (curSlot >= 0 && curSlot < 3) {
                    s_modules[curSlot] = DecoModule();
                    s_modules[curSlot].sourceLevel = parts[1];
                } else {
                    curSlot = -1;
                }
            }
        } else if (line.rfind("COL|", 0) == 0 && curSlot >= 0) {
            std::stringstream ss(line.substr(4));
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 6) {
                ModuleColor c;
                c.channelID = std::stoi(parts[0]);
                c.color = { (GLubyte)std::stoi(parts[1]), (GLubyte)std::stoi(parts[2]), (GLubyte)std::stoi(parts[3]) };
                c.blending = (std::stoi(parts[4]) != 0);
                c.opacity = std::stof(parts[5]);
                s_modules[curSlot].colors.push_back(c);
            }
        } else if (line.rfind("OBJ|", 0) == 0 && curSlot >= 0) {
            std::stringstream ss(line.substr(4));
            std::string tok;
            std::vector<std::string> parts;
            while (std::getline(ss, tok, '|')) parts.push_back(tok);
            if (parts.size() >= 13) {
                ModuleObj o;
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
                s_modules[curSlot].objects.push_back(o);
            }
        }
    }
}

void DecoratorEngine::saveModulesToDisk() {
    auto path = getModulesFilePath();
    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) return;

    for (int slot = 0; slot < 3; ++slot) {
        auto const& m = s_modules[slot];
        if (m.objects.empty()) continue;
        std::string safeName = m.sourceLevel;
        std::replace(safeName.begin(), safeName.end(), '|', '-');
        std::replace(safeName.begin(), safeName.end(), '\n', ' ');

        out << fmt::format("MOD|{}|{}\n", slot, safeName);
        for (auto const& c : m.colors) {
            out << fmt::format("COL|{}|{}|{}|{}|{}|{:.2f}\n", c.channelID, c.color.r, c.color.g, c.color.b, c.blending ? 1 : 0, c.opacity);
        }
        for (auto const& o : m.objects) {
            out << fmt::format(
                "OBJ|{}|{:.2f}|{:.2f}|{:.1f}|{:.2f}|{:.2f}|{}|{}|{}|{}|{}|{}|{}\n",
                o.objectID, o.dx, o.dy, o.rot, o.scaleX, o.scaleY,
                o.flipX ? 1 : 0, o.flipY ? 1 : 0, o.zLayer, o.zOrder, o.color1, o.color2, o.noGlow ? 1 : 0
            );
        }
    }
}

int DecoratorEngine::captureModule(EditorUI* ui, int slot) {
    loadModulesIfNeeded();
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor || slot < 0 || slot >= 3) return 0;

    CCArray* targets = ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    std::vector<GameObject*> decoObjs;
    std::set<int> usedColors;
    float minX = std::numeric_limits<float>::max(), maxX = std::numeric_limits<float>::lowest();
    float minY = std::numeric_limits<float>::max(), maxY = std::numeric_limits<float>::lowest();

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj || obj->m_objectType != GameObjectType::Decoration) continue;
        decoObjs.push_back(obj);
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxX = std::max(maxX, pos.x);
        minY = std::min(minY, pos.y);
        maxY = std::max(maxY, pos.y);
        if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0) usedColors.insert(obj->m_baseColor->m_colorID);
        if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0) usedColors.insert(obj->m_detailColor->m_colorID);
    }

    if (decoObjs.empty()) return 0;

    float cx = (minX + maxX) * 0.5f;
    float cy = (minY + maxY) * 0.5f;

    DecoModule mod;
    mod.sourceLevel = (editor->m_level && !std::string(editor->m_level->m_levelName).empty())
        ? std::string(editor->m_level->m_levelName) : "Nivel";

    if (editor->m_levelSettings && editor->m_levelSettings->m_effectManager) {
        auto* em = editor->m_levelSettings->m_effectManager;
        for (int cid : usedColors) {
            if (auto* ca = em->getColorAction(cid)) {
                mod.colors.push_back({ cid, ca->m_fromColor, ca->m_blending, ca->m_fromOpacity });
            }
        }
    }

    size_t limit = std::min<size_t>(decoObjs.size(), 150);
    for (size_t i = 0; i < limit; ++i) {
        auto* obj = decoObjs[i];
        auto pos = obj->getPosition();
        ModuleObj o;
        o.objectID = obj->m_objectID;
        o.dx = pos.x - cx;
        o.dy = pos.y - cy;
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
        mod.objects.push_back(o);
    }

    s_modules[slot] = std::move(mod);
    saveModulesToDisk();
    return static_cast<int>(s_modules[slot].objects.size());
}

int DecoratorEngine::getModuleCount(int slot) {
    loadModulesIfNeeded();
    if (slot < 0 || slot >= 3) return 0;
    return static_cast<int>(s_modules[slot].objects.size());
}

std::string DecoratorEngine::getModuleLabel(int slot) {
    loadModulesIfNeeded();
    static char const* names[3] = { "Relleno", "Borde", "Adorno" };
    if (slot < 0 || slot >= 3) return "";
    if (s_modules[slot].objects.empty()) return fmt::format("{}: Vacio", names[slot]);
    return fmt::format("{}: {} ({} obj)", names[slot], s_modules[slot].sourceLevel, s_modules[slot].objects.size());
}

int DecoratorEngine::decorateWithModules(EditorUI* ui, bool hideLayout, bool useGlow, bool wholeLevel) {
    loadModulesIfNeeded();
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) return 0;

    if (s_modules[0].objects.empty() && s_modules[1].objects.empty() && s_modules[2].objects.empty()) {
        return 0;
    }

    CCArray* targets = wholeLevel ? editor->m_objects : ui->getSelectedObjects();
    if (!targets || targets->count() == 0) return 0;

    // Mapear colores de los 3 módulos a canales 201..248
    std::map<int, int> colorMap[3];
    int nextCh = 201;
    for (int slot = 0; slot < 3; ++slot) {
        for (auto const& c : s_modules[slot].colors) {
            if (c.channelID >= 1000) {
                colorMap[slot][c.channelID] = c.channelID;
                continue;
            }
            if (nextCh <= 248) {
                int mapped = nextCh++;
                colorMap[slot][c.channelID] = mapped;
                setupColorChannel(editor, mapped, c.color, c.blending, c.opacity);
            }
        }
    }

    if (hideLayout) {
        setupColorChannel(editor, 249, { 0, 0, 0 }, false, 0.f);
    }

    std::vector<GameObject*> solidBlocks;
    float refX = 0.f, refY = 0.f;
    bool hasRef = false;

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj || obj->m_objectType != GameObjectType::Solid) continue;
        if (!hasRef && isOrthogonalRot(obj->getRotation())) {
            refX = obj->getPositionX();
            refY = obj->getPositionY();
            hasRef = true;
        }
        solidBlocks.push_back(obj);
    }

    if (solidBlocks.empty()) return 0;

    std::set<std::pair<int, int>> solidGrid;
    for (auto* obj : solidBlocks) {
        if (isOrthogonalRot(obj->getRotation())) {
            solidGrid.insert({
                static_cast<int>(std::round((obj->getPositionX() - refX) / 30.f)),
                static_cast<int>(std::round((obj->getPositionY() - refY) / 30.f))
            });
        }
    }

    int spawned = 0;
    auto spawnModuleAt = [&](int slot, CCPoint basePos, float rotOffsetDeg) {
        for (auto const& mo : s_modules[slot].objects) {
            auto offset = rotateVec(mo.dx, mo.dy, rotOffsetDeg);
            auto* d = createSafeDeco(editor, mo.objectID, { basePos.x + offset.x, basePos.y + offset.y });
            if (!d) continue;
            d->setRotation(mo.rot + rotOffsetDeg);
            d->setScaleX(mo.scaleX);
            d->setScaleY(mo.scaleY);
            d->setFlipX(mo.flipX);
            d->setFlipY(mo.flipY);
            applyLayering(d, 2, static_cast<ZLayer>(mo.zLayer), mo.zOrder, !useGlow ? true : mo.noGlow);
            if (d->m_baseColor && mo.color1 > 0) {
                d->m_baseColor->m_colorID = colorMap[slot].count(mo.color1) ? colorMap[slot][mo.color1] : mo.color1;
            }
            if (d->m_detailColor && mo.color2 > 0) {
                d->m_detailColor->m_colorID = colorMap[slot].count(mo.color2) ? colorMap[slot][mo.color2] : mo.color2;
            }
            spawned++;
        }
    };

    for (auto* obj : solidBlocks) {
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool ortho = isOrthogonalRot(rot);
        int gx = static_cast<int>(std::round((pos.x - refX) / 30.f));
        int gy = static_cast<int>(std::round((pos.y - refY) / 30.f));

        if (hideLayout) {
            applyLayering(obj, 1, ZLayer::B2, -15, true);
            if (obj->m_baseColor) obj->m_baseColor->m_colorID = 249;
            if (obj->m_detailColor) obj->m_detailColor->m_colorID = 249;
        }

        // 0: Relleno en cada bloque sólido
        if (!s_modules[0].objects.empty()) {
            spawnModuleAt(0, pos, ortho ? 0.f : rot);
        }

        // 1: Borde solo en caras expuestas (rotado según la cara)
        if (!s_modules[1].objects.empty()) {
            bool hasTop    = ortho && solidGrid.count({ gx, gy + 1 });
            bool hasBottom = ortho && solidGrid.count({ gx, gy - 1 });
            bool hasLeft   = ortho && solidGrid.count({ gx - 1, gy });
            bool hasRight  = ortho && solidGrid.count({ gx + 1, gy });

            if (!ortho) {
                spawnModuleAt(1, pos, rot);
            } else {
                if (!hasTop)    spawnModuleAt(1, { pos.x, pos.y + 12.f }, 0.f);
                if (!hasBottom) spawnModuleAt(1, { pos.x, pos.y - 12.f }, 180.f);
                if (!hasLeft)   spawnModuleAt(1, { pos.x - 12.f, pos.y }, -90.f);
                if (!hasRight)  spawnModuleAt(1, { pos.x + 12.f, pos.y }, 90.f);

                // 2: Adorno en esquinas exteriores
                if (!s_modules[2].objects.empty()) {
                    if (!hasTop && !hasLeft)     spawnModuleAt(2, { pos.x - 12.f, pos.y + 12.f }, 0.f);
                    if (!hasTop && !hasRight)    spawnModuleAt(2, { pos.x + 12.f, pos.y + 12.f }, 90.f);
                    if (!hasBottom && !hasLeft)  spawnModuleAt(2, { pos.x - 12.f, pos.y - 12.f }, -90.f);
                    if (!hasBottom && !hasRight) spawnModuleAt(2, { pos.x + 12.f, pos.y - 12.f }, 180.f);
                }
            }
        }
    }

    if (spawned > 0) {
        editor->updateOptions();
        ui->updateButtons();
    }
    return spawned;
}
