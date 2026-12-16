#include "DecoratorEngine.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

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

static std::string encodeBase64(std::vector<uint8_t> const& data) {
    static char const* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    int val = 0, valb = -6;
    for (uint8_t c : data) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(tbl[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(tbl[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}

std::string DecoratorEngine::buildAIPayload(
    EditorUI* ui,
    std::string const& userPrompt,
    bool useGlow,
    bool useRefImage,
    bool wholeLevel,
    std::string& outError
) {
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) {
        outError = "No estas dentro del editor.";
        return "";
    }

    CCArray* targets = wholeLevel ? editor->m_objects : ui->getSelectedObjects();
    if (!targets || targets->count() == 0) {
        outError = "Selecciona bloques primero o activa 'Todo el Nivel'.";
        return "";
    }

    int solidCount = 0, slopeCount = 0, hazardCount = 0;
    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
        if (obj->m_objectType == GameObjectType::Solid) solidCount++;
        else if (obj->m_objectType == GameObjectType::Slope) slopeCount++;
        else if (obj->m_objectType == GameObjectType::Hazard) hazardCount++;
    }

    if (solidCount + slopeCount + hazardCount == 0) {
        outError = "No hay bloques solidos, rampas o pinchos seleccionados.";
        return "";
    }

    std::string sysInstruction =
        "Eres director de arte de Geometry Dash 2.2091. Analiza la imagen de referencia (si hay) y la peticion del usuario, y devuelve UNICAMENTE una receta JSON para que el motor construya el estilo en todo el tramo.\n"
        "IDS PERMITIDOS (sin hitbox):\n"
        "- fillID (relleno bloque 30x30): 211 (plano), 1011 (gradiente), 1012 (gradiente 2), 1292 (panel oscuro)\n"
        "- edgeID (linea borde): 1753 (linea gruesa), 1754 (linea fina), 1757 (linea doble), 507 (borde tech)\n"
        "- interiorID (detalle adentro del bloque): 1764 (cruz/nodo), 1766, 1767, 1887 (adornito), 1886, 1889, 508, 1107, 1830, 1853, 1629, 917, 472\n"
        "- cornerID (esquinas exteriores): 1887, 1764, 504, 1886, 508\n"
        "DEVUELVE EXACTAMENTE ESTE JSON:\n"
        "{\n"
        "  \"colors\": {\n"
        "    \"1000\": {\"r\":0,\"g\":0,\"b\":0,\"blend\":false,\"op\":1.0},\n"
        "    \"101\": {\"r\":20,\"g\":20,\"b\":25,\"blend\":false,\"op\":1.0},\n"
        "    \"102\": {\"r\":255,\"g\":255,\"b\":255,\"blend\":false,\"op\":1.0},\n"
        "    \"103\": {\"r\":255,\"g\":255,\"b\":255,\"blend\":true,\"op\":0.45},\n"
        "    \"104\": {\"r\":120,\"g\":120,\"b\":130,\"blend\":false,\"op\":1.0}\n"
        "  },\n"
        "  \"style\": {\n"
        "    \"fillID\": 211,\n"
        "    \"edgeID\": 1754,\n"
        "    \"edgeScaleY\": 1.1,\n"
        "    \"interiorID\": 1764,\n"
        "    \"interiorScale\": 0.65,\n"
        "    \"interiorRot\": 0,\n"
        "    \"interiorStep\": 1,\n"
        "    \"cornerID\": 1887,\n"
        "    \"cornerScale\": 0.45,\n"
        "    \"use3D\": true,\n"
        "    \"bevelDist\": 5.0,\n"
        "    \"useEdgeGlow\": true,\n"
        "    \"useAmbientGlow\": false\n"
        "  }\n"
        "}\n"
        "Notas: 1000 es fondo, 101 relleno bloque, 102 bordes/detalles principales, 103 glow, 104 relieve 3D/acento secundario. Ajusta todos los colores e IDs exactamente al estilo pedido o mostrado en la imagen.";

    std::string fullText = sysInstruction + "\n\nPETICION DEL USUARIO: " +
        (userPrompt.empty() ? std::string("Imita exactamente los colores, bordes y detalles de la imagen de referencia") : userPrompt) +
        (useGlow ? "\nGlow permitido: SI." : "\nGlow permitido: NO (pon useEdgeGlow:false, useAmbientGlow:false).");

    std::vector<matjson::Value> parts;
    parts.push_back(matjson::makeObject({ {"text", fullText} }));

    if (useRefImage) {
        std::string imgPath = Mod::get()->getSettingValue<asp::fs::Path>("reference-image").string();
        if (!imgPath.empty()) {
            std::ifstream f(imgPath, std::ios::binary | std::ios::ate);
            if (f.is_open()) {
                auto size = f.tellg();
                if (size > 0 && size < 4 * 1024 * 1024) {
                    f.seekg(0, std::ios::beg);
                    std::vector<uint8_t> buf(static_cast<size_t>(size));
                    if (f.read(reinterpret_cast<char*>(buf.data()), size)) {
                        std::string lower = imgPath;
                        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
                        std::string mime = (lower.ends_with(".jpg") || lower.ends_with(".jpeg")) ? "image/jpeg" : "image/png";
                        parts.push_back(matjson::makeObject({
                            {"inline_data", matjson::makeObject({
                                {"mime_type", mime},
                                {"data", encodeBase64(buf)}
                            })}
                        }));
                    }
                }
            }
        }
    }

    auto body = matjson::makeObject({
        {"contents", std::vector<matjson::Value>{
            matjson::makeObject({ {"parts", parts} })
        }},
        {"generationConfig", matjson::makeObject({
            {"responseMimeType", "application/json"},
            {"temperature", 0.5}
        })}
    });

    return body.dump(matjson::NO_INDENTATION);
}

int DecoratorEngine::applyAIResponse(
    EditorUI* ui,
    std::string const& rawResponseBody,
    bool hideLayout,
    bool useGlow,
    bool wholeLevel,
    std::string& outError
) {
    auto* editor = LevelEditorLayer::get();
    if (!ui || !editor) {
        outError = "Editor no disponible.";
        return 0;
    }

    auto parsedRoot = matjson::parse(rawResponseBody);
    if (!parsedRoot.isOk()) {
        outError = "La API no devolvio un JSON valido.";
        return 0;
    }

    auto root = parsedRoot.unwrap();
    if (root.contains("error")) {
        outError = root["error"]["message"].asString().unwrapOr("Error desconocido de Gemini API.");
        return 0;
    }

    if (!root.contains("candidates") || !root["candidates"].isArray() || root["candidates"].asArray().unwrap().empty()) {
        outError = "La IA no devolvio candidatos.";
        return 0;
    }

    std::string aiText = root["candidates"][0]["content"]["parts"][0]["text"].asString().unwrapOr("");
    if (aiText.empty()) {
        outError = "Respuesta vacia de la IA.";
        return 0;
    }

    auto firstBrace = aiText.find('{');
    auto lastBrace = aiText.rfind('}');
    if (firstBrace != std::string::npos && lastBrace != std::string::npos && lastBrace > firstBrace) {
        aiText = aiText.substr(firstBrace, lastBrace - firstBrace + 1);
    }

    auto parsedAI = matjson::parse(aiText);
    if (!parsedAI.isOk()) {
        outError = "La IA devolvio formato invalido. Intenta de nuevo.";
        return 0;
    }

    auto aiJson = parsedAI.unwrap();

    // 1. Configurar colores de la IA
    ccColor3B bgCol = { 0, 0, 0 };
    if (aiJson.contains("colors") && aiJson["colors"].isObject()) {
        for (auto const& [key, val] : aiJson["colors"]) {
            int cid = 0;
            try { cid = std::stoi(key); } catch (...) { continue; }
            ccColor3B col = {
                static_cast<GLubyte>(std::clamp<int>(val["r"].asInt().unwrapOr(255), 0, 255)),
                static_cast<GLubyte>(std::clamp<int>(val["g"].asInt().unwrapOr(255), 0, 255)),
                static_cast<GLubyte>(std::clamp<int>(val["b"].asInt().unwrapOr(255), 0, 255))
            };
            if (cid == 1000) bgCol = col;
            bool blend = val["blend"].asBool().unwrapOr(false);
            float op = static_cast<float>(std::clamp(val["op"].asDouble().unwrapOr(1.0), 0.05, 1.0));
            setupColorChannel(editor, cid, col, blend, op);
        }
    }

    // 2. Leer receta de estilo
    int fillID = 211;
    int edgeID = 1754;
    float edgeScaleY = 1.0f;
    int interiorID = 1764;
    float interiorScale = 0.65f;
    float interiorRot = 0.f;
    int interiorStep = 1;
    int cornerID = 1887;
    float cornerScale = 0.45f;
    bool use3D = true;
    float bevelDist = 5.f;
    bool useEdgeGlow = useGlow;
    bool useAmbientGlow = false;

    if (aiJson.contains("style") && aiJson["style"].isObject()) {
        auto st = aiJson["style"];
        fillID = static_cast<int>(st["fillID"].asInt().unwrapOr(211));
        edgeID = static_cast<int>(st["edgeID"].asInt().unwrapOr(1754));
        edgeScaleY = static_cast<float>(std::clamp(st["edgeScaleY"].asDouble().unwrapOr(1.0), 0.5, 2.0));
        interiorID = static_cast<int>(st["interiorID"].asInt().unwrapOr(1764));
        interiorScale = static_cast<float>(std::clamp(st["interiorScale"].asDouble().unwrapOr(0.65), 0.2, 1.5));
        interiorRot = static_cast<float>(st["interiorRot"].asDouble().unwrapOr(0.0));
        interiorStep = std::max(1, static_cast<int>(st["interiorStep"].asInt().unwrapOr(1)));
        cornerID = static_cast<int>(st["cornerID"].asInt().unwrapOr(1887));
        cornerScale = static_cast<float>(std::clamp(st["cornerScale"].asDouble().unwrapOr(0.45), 0.2, 1.2));
        use3D = st["use3D"].asBool().unwrapOr(true);
        bevelDist = static_cast<float>(std::clamp(st["bevelDist"].asDouble().unwrapOr(5.0), 2.0, 9.0));
        useEdgeGlow = useGlow && st["useEdgeGlow"].asBool().unwrapOr(true);
        useAmbientGlow = useGlow && st["useAmbientGlow"].asBool().unwrapOr(false);
    }

    if (hideLayout) {
        setupColorChannel(editor, 241, { 0, 0, 0 }, false, 0.f);
    }

    // 3. Construir la receta sobre TODOS los objetos seleccionados
    CCArray* targets = wholeLevel ? editor->m_objects : ui->getSelectedObjects();
    if (!targets || targets->count() == 0) {
        outError = "No hay objetos seleccionados.";
        return 0;
    }

    std::vector<GameObject*> solidBlocks;
    std::vector<GameObject*> slopes;
    std::vector<GameObject*> hazards;

    float minX = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::lowest();
    float refX = 0.f, refY = 0.f;
    bool hasRef = false;

    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
        auto pos = obj->getPosition();
        minX = std::min(minX, pos.x);
        maxY = std::max(maxY, pos.y);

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
        }
    }

    if (solidBlocks.empty() && slopes.empty() && hazards.empty()) {
        outError = "No hay bloques, rampas o pinchos seleccionados.";
        return 0;
    }

    std::set<std::pair<int, int>> solidGrid;
    for (auto* obj : solidBlocks) {
        if (isOrthogonalRot(obj->getRotation())) {
            auto pos = obj->getPosition();
            solidGrid.insert({
                static_cast<int>(std::round((pos.x - refX) / 30.f)),
                static_cast<int>(std::round((pos.y - refY) / 30.f))
            });
        }
    }

    int spawned = 0;
    auto addDecoObj = [&](int id, CCPoint pos, float rotDeg, float sx, float sy, int layerOff, ZLayer zl, int zo, int cid, bool noGlow) {
        auto* d = createSafeDeco(editor, id, pos);
        if (!d) d = createSafeDeco(editor, 211, pos);
        if (!d) return;
        d->setRotation(rotDeg);
        d->setScaleX(sx);
        d->setScaleY(sy);
        applyLayering(d, 1 + layerOff, zl, zo, noGlow);
        if (d->m_baseColor) d->m_baseColor->m_colorID = cid;
        if (d->m_detailColor) d->m_detailColor->m_colorID = cid;
        spawned++;
    };

    int perimCount = 0;
    for (auto* obj : solidBlocks) {
        auto pos = obj->getPosition();
        float rot = obj->getRotation();
        bool ortho = isOrthogonalRot(rot);
        int gx = static_cast<int>(std::round((pos.x - refX) / 30.f));
        int gy = static_cast<int>(std::round((pos.y - refY) / 30.f));

        // Bloque base del layout (invisible si hideLayout, o coloreado en 101)
        applyLayering(obj, 1, ZLayer::B2, -15, true);
        int baseCol = hideLayout ? 241 : 101;
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = baseCol;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = baseCol;

        // Relleno sólido completo en cada bloque
        addDecoObj(fillID, pos, ortho ? 0.f : rot, 1.0f, 1.0f, 0, ZLayer::B2, -5, 101, true);

        bool hasTop    = ortho && solidGrid.count({ gx, gy + 1 });
        bool hasBottom = ortho && solidGrid.count({ gx, gy - 1 });
        bool hasLeft   = ortho && solidGrid.count({ gx - 1, gy });
        bool hasRight  = ortho && solidGrid.count({ gx + 1, gy });
        bool isInterior = hasTop && hasBottom && hasLeft && hasRight;

        // Relieve 3D externo
        if (use3D && !isInterior) {
            float bx = (!hasRight) ? bevelDist : ((!hasLeft) ? -bevelDist : bevelDist * 0.7f);
            float by = (!hasBottom) ? -bevelDist : ((!hasTop) ? bevelDist : -bevelDist * 0.7f);
            addDecoObj(211, { pos.x + bx, pos.y + by }, ortho ? 0.f : rot, 1.0f, 1.0f, 0, ZLayer::B2, -10, 104, true);
        }

        // Detalle interior según step de la receta IA
        if ((std::abs(gx) % interiorStep == 0) && (std::abs(gy) % interiorStep == 0)) {
            addDecoObj(interiorID, pos, (ortho ? 0.f : rot) + interiorRot, interiorScale, interiorScale, 1, ZLayer::B1, 2, 102, !useGlow);
        }

        // Bordes exteriores únicamente en caras expuestas
        if (!isInterior) {
            perimCount++;
            auto addFace = [&](float wx, float wy) {
                float faceDeg = normalToDeg(wx, wy);
                addDecoObj(edgeID, { pos.x + wx * 14.2f, pos.y + wy * 14.2f }, faceDeg, 1.0f, edgeScaleY, 2, ZLayer::T1, 10, 102, true);
                if (useEdgeGlow) {
                    addDecoObj(503, { pos.x + wx * 15.f, pos.y + wy * 15.f }, faceDeg, 1.05f, 1.15f, 3, ZLayer::T1, 18, 103, false);
                }
            };

            if (!ortho) {
                auto nTop = rotateVec(0.f, 1.f, rot);
                addFace(nTop.x, nTop.y);
            } else {
                if (!hasTop)    addFace(0.f, 1.f);
                if (!hasBottom) addFace(0.f, -1.f);
                if (!hasLeft)   addFace(-1.f, 0.f);
                if (!hasRight)  addFace(1.f, 0.f);

                auto addCorner = [&](float cx, float cy) {
                    addDecoObj(cornerID, { pos.x + cx * 10.f, pos.y + cy * 10.f }, 45.f, cornerScale, cornerScale, 2, ZLayer::T1, 12, 102, !useGlow);
                };
                if (!hasTop && !hasLeft)     addCorner(-1.f, 1.f);
                if (!hasTop && !hasRight)    addCorner(1.f, 1.f);
                if (!hasBottom && !hasLeft)  addCorner(-1.f, -1.f);
                if (!hasBottom && !hasRight) addCorner(1.f, -1.f);
            }

            if (useAmbientGlow && (perimCount % 6 == 0)) {
                addDecoObj(1888, pos, 0.f, 2.4f, 2.4f, 4, ZLayer::T1, 20, 103, false);
            }
        }
    }

    // Rampas (Slopes) con ángulo exacto
    for (auto* sl : slopes) {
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

        applyLayering(sl, 1, ZLayer::B2, -4, true);
        if (sl->m_baseColor) sl->m_baseColor->m_colorID = 101;
        if (sl->m_detailColor) sl->m_detailColor->m_colorID = 102;

        addDecoObj(edgeID, pos, slopeDeg, hypScale, edgeScaleY, 2, ZLayer::T1, 10, 102, true);
        if (useEdgeGlow) {
            addDecoObj(503, { pos.x + ux * 12.f, pos.y + uy * 12.f }, slopeDeg, hypScale * 1.05f, 1.15f, 3, ZLayer::T1, 18, 103, false);
        }
        spawned++;
    }

    // Pinchos / Sierras (Hazards)
    for (auto* hz : hazards) {
        applyLayering(hz, 2, ZLayer::T1, 8, !useGlow);
        if (hz->m_baseColor) hz->m_baseColor->m_colorID = 101;
        if (hz->m_detailColor) hz->m_detailColor->m_colorID = 102;
        spawned++;
    }

    // Trigger de Color BG al inicio del tramo
    if (spawned > 0) {
        float triggerX = std::max(0.f, minX - 30.f);
        if (auto* bg = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, maxY + 150.f }, false))) {
            bg->m_triggerTargetColor = bgCol;
            bg->m_targetGroupID = 1000;
            bg->m_duration = 0.25f;
            applyLayering(bg, 5, ZLayer::T1, 1, true);
        }
        editor->updateOptions();
        ui->updateButtons();
    } else {
        outError = "No se pudo decorar el tramo.";
    }

    return spawned;
}
