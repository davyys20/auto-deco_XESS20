auto* decoSpr = ButtonSprite::create("Decorar", 95, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.65f);
    auto* decoBtn = CCMenuItemExt::createSpriteExtra(decoSpr, [this](CCObject*) {
        int count = DecoratorEngine::decorate(m_editorUI, m_config);
        if (count == 0) {
            FLAlertLayer::create("Auto Decorator", "Selecciona bloques primero o activa 'Todo el Nivel'.", "OK")->show();
        } else {
            Notification::create(fmt::format("{} aplicado ({} detalles)", m_config.name, count), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    decoBtn->setPosition({ winSize.width / 2.f - 75.f, 28.f });
    menu->addChild(decoBtn);

    auto* copySpr = ButtonSprite::create("Copiar Plantilla", 120, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.45f);
    auto* copyBtn = CCMenuItemExt::createSpriteExtra(copySpr, [this](CCObject*) {
        int count = DecoratorEngine::exportTemplateToClipboard(m_editorUI);
        if (count == 0) {
            FLAlertLayer::create("Copiar Plantilla", "Selecciona un tramo decorado primero (sin objetos de hitbox).", "OK")->show();
        } else {
            Notification::create(fmt::format("Copiados {} objetos deco al portapapeles", count), NotificationIcon::Success)->show();
        }
    });
    copyBtn->setPosition({ winSize.width / 2.f + 75.f, 28.f });
    menu->addChild(copyBtn);
