#include "DecoratorEngine.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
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

    std::vector<matjson::Value> blocksJson;
    size_t count = 0;
    for (auto* obj : CCArrayExt<GameObject*>(targets)) {
        if (!obj) continue;
        std::string kind;
        if (obj->m_objectType == GameObjectType::Solid) kind = "solid";
        else if (obj->m_objectType == GameObjectType::Slope) kind = "slope";
        else if (obj->m_objectType == GameObjectType::Hazard) kind = "hazard";
        else continue;

        auto pos = obj->getPosition();
        blocksJson.push_back(matjson::makeObject({
            {"t", kind},
            {"x", std::round(pos.x * 10.f) / 10.f},
            {"y", std::round(pos.y * 10.f) / 10.f},
            {"r", std::round(obj->getRotation())},
            {"fx", obj->isFlipX()},
            {"fy", obj->isFlipY()}
        }));

        if (++count >= 160) break;
    }

    if (blocksJson.empty()) {
        outError = "No hay bloques solidos, rampas o pinchos seleccionados.";
        return "";
    }

    std::string sysInstruction =
        "Eres un creador experto de Geometry Dash 2.2091. Tu trabajo es generar decoracion creativa fusionando objetos reales sobre el layout dado.\n"
        "REGLAS ESTRICTAS:\n"
        "1. Responde UNICAMENTE con un objeto JSON valido sin markdown.\n"
        "2. USA SOLO ESTOS IDS DE DECORACION SIN HITBOX:\n"
        "   - Rellenos/Bloques: 211 (bloque plano), 1011 (gradiente), 1012 (gradiente 2), 1292 (panel oscuro), 507 (borde tech), 508 (detalle bloque)\n"
        "   - Glows: 1888 (glow radial grande), 503 (glow direccional borde), 504 (glow esquina)\n"
        "   - Lineas/Detalles: 1753, 1754, 1757 (lineas finas), 1886, 1887, 1889 (adornos glow), 1764, 1766, 1767 (particulas/nodos), 917, 472, 1107, 1830, 1853, 1629\n"
        "3. Cada bloque 'solid' mide 30x30 unidades centrado en (x,y). Fusiona varios objetos (base + detalle + borde + glow) sobre las coordenadas dadas y pon decoracion ambiental en bordes sin bloquear el camino.\n"
        "4. Formato JSON exacto:\n"
        "{\n"
        "  \"colors\": {\n"
        "    \"1000\": {\"r\":0,\"g\":0,\"b\":0,\"blend\":false,\"op\":1.0},\n"
        "    \"101\": {\"r\":15,\"g\":15,\"b\":25,\"blend\":false,\"op\":1.0},\n"
        "    \"102\": {\"r\":0,\"g\":220,\"b\":180,\"blend\":false,\"op\":1.0},\n"
        "    \"103\": {\"r\":80,\"g\":255,\"b\":220,\"blend\":true,\"op\":0.65},\n"
        "    \"104\": {\"r\":0,\"g\":180,\"b\":255,\"blend\":true,\"op\":0.30}\n"
        "  },\n"
        "  \"objects\": [\n"
        "    {\"id\":211,\"x\":105,\"y\":105,\"rot\":0,\"sx\":1.0,\"sy\":1.0,\"fx\":false,\"fy\":false,\"zl\":-3,\"zo\":-2,\"c1\":101,\"c2\":102,\"ng\":true}\n"
        "  ]\n"
        "}\n"
        "Valores zl validos: -5 (B3), -3 (B2), -1 (B1), 1 (T1), 3 (T2). Genera entre 40 y 220 objetos bien compuestos.";

    std::string fullText = sysInstruction + "\n\nPETICION DEL USUARIO: " +
        (userPrompt.empty() ? std::string("Decora este tramo con un estilo moderno y contrastado") : userPrompt) +
        (useGlow ? "\nGlow activado: SI." : "\nGlow activado: NO (pon ng:true en todo).") +
        "\nLAYOUT SELECCIONADO:\n" + matjson::Value(blocksJson).dump(matjson::NO_INDENTATION);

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
            {"temperature", 0.7}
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

    // Limpia posibles bloques markdown ```json ... ```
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

    // Configurar colores devueltos por la IA
    if (aiJson.contains("colors") && aiJson["colors"].isObject()) {
        for (auto const& [key, val] : aiJson["colors"]) {
            int cid = 0;
            try { cid = std::stoi(key); } catch (...) { continue; }
            ccColor3B col = {
                static_cast<GLubyte>(std::clamp<int>(val["r"].asInt().unwrapOr(255), 0, 255)),
                static_cast<GLubyte>(std::clamp<int>(val["g"].asInt().unwrapOr(255), 0, 255)),
                static_cast<GLubyte>(std::clamp<int>(val["b"].asInt().unwrapOr(255), 0, 255))
            };
            bool blend = val["blend"].asBool().unwrapOr(false);
            float op = static_cast<float>(std::clamp(val["op"].asDouble().unwrapOr(1.0), 0.05, 1.0));
            setupColorChannel(editor, cid, col, blend, op);
        }
    }

    // Ocultar bloques del layout si el usuario activo la opcion
    if (hideLayout) {
        setupColorChannel(editor, 241, { 0, 0, 0 }, false, 0.f);
        CCArray* targets = wholeLevel ? editor->m_objects : ui->getSelectedObjects();
        if (targets) {
            for (auto* obj : CCArrayExt<GameObject*>(targets)) {
                if (obj && obj->m_objectType == GameObjectType::Solid) {
                    applyLayering(obj, 1, ZLayer::B2, -15, true);
                    if (obj->m_baseColor) obj->m_baseColor->m_colorID = 241;
                    if (obj->m_detailColor) obj->m_detailColor->m_colorID = 241;
                }
            }
        }
    }

    int spawned = 0;
    if (aiJson.contains("objects") && aiJson["objects"].isArray()) {
        for (auto const& item : aiJson["objects"].asArray().unwrap()) {
            int id = static_cast<int>(item["id"].asInt().unwrapOr(0));
            float x = static_cast<float>(item["x"].asDouble().unwrapOr(0.0));
            float y = static_cast<float>(item["y"].asDouble().unwrapOr(0.0));
            if (id <= 0) continue;

            auto* d = createSafeDeco(editor, id, { x, y });
            if (!d) continue;

            d->setRotation(static_cast<float>(item["rot"].asDouble().unwrapOr(0.0)));
            d->setScaleX(static_cast<float>(std::clamp(item["sx"].asDouble().unwrapOr(1.0), 0.1, 6.0)));
            d->setScaleY(static_cast<float>(std::clamp(item["sy"].asDouble().unwrapOr(1.0), 0.1, 6.0)));
            d->setFlipX(item["fx"].asBool().unwrapOr(false));
            d->setFlipY(item["fy"].asBool().unwrapOr(false));

            int zl = static_cast<int>(item["zl"].asInt().unwrapOr(-1));
            int zo = static_cast<int>(item["zo"].asInt().unwrapOr(0));
            bool ng = !useGlow ? true : item["ng"].asBool().unwrapOr(false);
            applyLayering(d, 2, static_cast<ZLayer>(zl), zo, ng);

            int c1 = static_cast<int>(item["c1"].asInt().unwrapOr(101));
            int c2 = static_cast<int>(item["c2"].asInt().unwrapOr(102));
            if (d->m_baseColor && c1 > 0) d->m_baseColor->m_colorID = c1;
            if (d->m_detailColor && c2 > 0) d->m_detailColor->m_colorID = c2;

            spawned++;
        }
    }

    if (spawned > 0) {
        editor->updateOptions();
        ui->updateButtons();
    } else {
        outError = "La IA no genero objetos decorativos validos.";
    }

    return spawned;
}
