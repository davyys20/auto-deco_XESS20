#include "DecoratorEngine.hpp"
#include <algorithm>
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

    // 1. Fondo del nivel (Canal 1000)
    if (auto* bg = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY }, false))) {
        bg->m_triggerTargetColor = config.bgColor;
        bg->m_targetGroupID = 1000;
        bg->m_duration = 0.35f;
        applyLayering(bg, triggerLayer, ZLayer::T1, 1, true);
        createdObjs->addObject(bg);
    }

    // 2. Color Base / Relleno (Canal 101)
    if (auto* col1 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 30.f }, false))) {
        col1->m_triggerTargetColor = config.primaryColor;
        col1->m_targetGroupID = 101;
        col1->m_duration = 0.25f;
        applyLayering(col1, triggerLayer, ZLayer::T1, 2, true);
        createdObjs->addObject(col1);
    }

    // 3. Color Secundario / Bordes (Canal 102)
    if (auto* col2 = static_cast<EffectGameObject*>(editor->createObject(899, { triggerX, baseY + 60.f }, false))) {
        col2->m_triggerTargetColor = config.secondaryColor;
        col2->m_targetGroupID = 102;
        col2->m_duration = 0.25f;
        applyLayering(col2, triggerLayer, ZLayer::T1, 3, true);
        createdObjs->addObject(col2);
    }

    // 4. Pulse Trigger en Glow (Canal 103)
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

    // Inicializa los colores en el editor para que NO se vean blancos
    setupColorChannel(editor, 1000, config.bgColor, false, 1.f);
    setupColorChannel(editor, 101, config.primaryColor, false, 1.f);
    setupColorChannel(editor, 102, config.secondaryColor, false, 1.f);
    setupColorChannel(editor, 103, config.glowColor, true, 0.55f); // Blending activado para Glow

    // Mapa de celdas 30x30 de bloques sólidos para detectar bordes exteriores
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
            int gx = static_cast<int>(std::round(pos.x / 30.f));
            int gy = static_cast<int>(std::round(pos.y / 30.f));
            solidGrid.insert({ gx, gy });
            solidBlocks.push_back(obj);
        } else if (obj->m_objectType == GameObjectType::Hazard) {
            hazards.push_back(obj);
        }
    }

    if (solidBlocks.empty() && hazards.empty()) return 0;

    auto* createdObjs = CCArray::create();
    int decoratedCount = 0;

    for (auto* obj : solidBlocks) {
        auto pos = obj->getPosition();
        int gx = static_cast<int>(std::round(pos.x / 30.f));
        int gy = static_cast<int>(std::round(pos.y / 30.f));

        // 1. Base oscura en el bloque original
        applyLayering(obj, config.baseEditorLayer, ZLayer::B1, -5, !config.useGlow);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = 101;
        if (obj->m_detailColor) obj->m_detailColor->m_colorID = 102;

        // 2. Relieve 3D detrás del bloque
        if (config.use3DBevel) {
            if (auto* bevel = editor->createObject(211, { pos.x + 5.f, pos.y - 5.f }, false)) {
                applyLayering(bevel, config.baseEditorLayer, ZLayer::B2, -12, true);
                if (bevel->m_baseColor) bevel->m_baseColor->m_colorID = 101;
                createdObjs->addObject(bevel);
                decoratedCount++;
            }
        }

        // 3. Detalle interno tipo cuadrícula/puntos tecnológicos (pequeño, no tapa el bloque)
        if ((gx + gy) % 2 == 0) {
            if (auto* dot = editor->createObject(211, pos, false)) {
                dot->setScale(0.24f);
                applyLayering(dot, config.baseEditorLayer + 1, ZLayer::B1, 2, true);
                if (dot->m_baseColor) dot->m_baseColor->m_colorID = 102;
                createdObjs->addObject(dot);
                decoratedCount++;
            }
        }

        // 4. Bordes neón/limpios SOLO en caras expuestas (donde no hay bloque vecino)
        auto addEdge = [&](float dx, float dy, float rot) {
            // Línea fina de borde (ID 1751)
            if (auto* edge = editor->createObject(1751, { pos.x + dx, pos.y + dy }, false)) {
                edge->setRotation(rot);
                applyLayering(edge, config.baseEditorLayer + 2, ZLayer::T1, 10, true);
                if (edge->m_baseColor) edge->m_baseColor->m_colorID = 102;
                createdObjs->addObject(edge);
                decoratedCount++;
            }
            // Tira de Glow exterior si el estilo usa Glow (ID 503 con Blending en canal 103)
            if (config.useGlow) {
                if (auto* glowStrip = editor->createObject(503, { pos.x + dx * 0.8f, pos.y + dy * 0.8f }, false)) {
                    glowStrip->setRotation(rot);
                    applyLayering(glowStrip, config.baseEditorLayer + 3, ZLayer::T1, 20, false);
                    if (glowStrip->m_baseColor) glowStrip->m_baseColor->m_colorID = 103;
                    createdObjs->addObject(glowStrip);
                    decoratedCount++;
                }
            }
        };

        if (!solidGrid.count({ gx, gy + 1 })) addEdge(0.f, 14.f, 0.f);     // Arriba
        if (!solidGrid.count({ gx, gy - 1 })) addEdge(0.f, -14.f, 180.f);  // Abajo
        if (!solidGrid.count({ gx - 1, gy })) addEdge(-14.f, 0.f, -90.f);  // Izquierda
        if (!solidGrid.count({ gx + 1, gy })) addEdge(14.f, 0.f, 90.f);    // Derecha
    }

    // 5. Pincho/Hazard: solo colorear y añadir aura sutil si hay glow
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
