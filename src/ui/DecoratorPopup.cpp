#include "DecoratorPopup.hpp"
#include "../core/DecoratorEngine.hpp"

using namespace geode::prelude;

DecoratorPopup* DecoratorPopup::create(EditorUI* ui) {
    auto ret = new DecoratorPopup();
    if (ret->init(ui)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DecoratorPopup::init(EditorUI* ui) {
    if (!Popup::init(440.f, 285.f)) return false;

    m_editorUI = ui;
    m_config = getPresetByIndex(0);

    this->setID("auto-decorator-popup");
    this->setTitle("Auto Decorator - 50 Estilos (GD 2.2091)");

    auto winSize = m_mainLayer->getContentSize();
    auto* menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(menu);

    m_styleLabel = CCLabelBMFont::create("Estilo: KOCMOC", "goldFont.fnt");
    m_styleLabel->setScale(0.55f);
    m_styleLabel->setPosition({ winSize.width / 2.f, winSize.height - 46.f });
    m_mainLayer->addChild(m_styleLabel);

    // --- LISTA DESLIZABLE DE 50 ESTILOS (IZQUIERDA) ---
    auto* listBg = CCScale9Sprite::create("square02b_001.png");
    listBg->setColor({ 0, 0, 0 });
    listBg->setOpacity(95);
    listBg->setContentSize({ 205.f, 175.f });
    listBg->setPosition({ 118.f, 142.f });
    m_mainLayer->addChild(listBg);

    auto* scroll = ScrollLayer::create({ 200.f, 170.f });
    scroll->setPosition({ 18.f, 57.f });
    m_mainLayer->addChild(scroll);

    auto const& presets = getAllStylePresets();
    float rowH = 28.f;
    float totalH = std::max(170.f, presets.size() * rowH);
    scroll->m_contentLayer->setContentSize({ 200.f, totalH });

    auto* listMenu = CCMenu::create();
    listMenu->setPosition({ 0.f, 0.f });
    listMenu->setContentSize({ 200.f, totalH });
    scroll->m_contentLayer->addChild(listMenu);

    for (size_t i = 0; i < presets.size(); ++i) {
        auto const& p = presets[i];
        float y = totalH - (i + 0.5f) * rowH;

        auto* rowBg = CCScale9Sprite::create("GJ_button_04.png");
        rowBg->setContentSize({ 192.f, 24.f });

        auto* btn = CCMenuItemExt::createSpriteExtra(rowBg, [this, i](CCObject*) {
            bool prevGlow = m_config.useGlow;
            bool prevTriggers = m_config.generateTriggers;
            bool prevWhole = m_config.decorateWholeLevel;
            bool prev3D = m_config.use3DBevel;
            m_config = getPresetByIndex(static_cast<int>(i));
            m_config.useGlow = prevGlow;
            m_config.generateTriggers = prevTriggers;
            m_config.decorateWholeLevel = prevWhole;
            m_config.use3DBevel = prev3D;
            this->updateStyleUI();
        });
        btn->setPosition({ 100.f, y });
        listMenu->addChild(btn);

        // Muestra visual de colores (Base, Borde, Glow, Fondo)
        auto addSwatch = [&](ccColor3B c, float x) {
            auto* sq = CCSprite::create("square02b_001.png");
            sq->setColor(c);
            sq->setScale(0.11f);
            sq->setPosition({ x, 12.f });
            rowBg->addChild(sq);
        };
        addSwatch(p.primaryColor, 14.f);
        addSwatch(p.secondaryColor, 26.f);
        addSwatch(p.glowColor, 38.f);

        auto* nameLbl = CCLabelBMFont::create(fmt::format("{}. {}", i + 1, p.name).c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setScale(0.32f);
        nameLbl->limitLabelWidth(135.f, 0.32f, 0.15f);
        nameLbl->setPosition({ 48.f, 12.f });
        rowBg->addChild(nameLbl);
    }
    scroll->moveToTop();

    // --- OPCIONES (DERECHA) ---
    auto addToggle = [&](char const* label, bool initial, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ 248.f, y });
        menu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.38f);
        lbl->setPosition({ 268.f, y });
        m_mainLayer->addChild(lbl);
    };

    addToggle("Glow y Blending", m_config.useGlow, 195.f, [this](bool v) { m_config.useGlow = v; });
    addToggle("Relieve 3D / Bevel", m_config.use3DBevel, 165.f, [this](bool v) { m_config.use3DBevel = v; });
    addToggle("Triggers (Color/Pulse)", m_config.generateTriggers, 135.f, [this](bool v) { m_config.generateTriggers = v; });
    addToggle("Todo el Nivel", m_config.decorateWholeLevel, 105.f, [this](bool v) { m_config.decorateWholeLevel = v; });

    // --- BOTÓN DECORAR ---
    auto* decoSpr = ButtonSprite::create("Decorar", 110, true, "goldFont.fnt", "GJ_button_01.png", 32.f, 0.7f);
    auto* decoBtn = CCMenuItemExt::createSpriteExtra(decoSpr, [this](CCObject*) {
        int count = DecoratorEngine::decorate(m_editorUI, m_config);
        if (count == 0) {
            FLAlertLayer::create("Auto Decorator", "Selecciona bloques primero o activa 'Todo el Nivel'.", "OK")->show();
        } else {
            Notification::create(fmt::format("{} aplicado ({} detalles)", m_config.name, count), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    decoBtn->setPosition({ winSize.width / 2.f, 28.f });
    menu->addChild(decoBtn);

    return true;
}

void DecoratorPopup::updateStyleUI() {
    m_styleLabel->setString(fmt::format("Estilo: {}", m_config.name).c_str());
}
