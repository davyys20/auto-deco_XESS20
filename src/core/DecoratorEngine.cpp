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
        // Ignora todo lo que tiene hitbox o triggers; guarda solo decoración visual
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

    // Resumen de IDs únicos usados (para analizar la temática)
    out += "IDS_UNICOS: ";
    for (auto const& [id, count] : idCounts) {
        out += fmt::format("{}({}), ", id, count);
    }
    out += "\n";

    // Paleta de colores y Blending
    out += "COLORES:\n";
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

    // Objetos detallados (máximo 250 por bloque para que quepa cómodo en el Bloc de notas)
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
