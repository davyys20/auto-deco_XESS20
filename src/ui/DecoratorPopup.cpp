#include "DecoratorPopup.hpp"
#include "../core/DecoratorEngine.hpp"
#include <Geode/ui/General.hpp>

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
    m_selectedPrefabIndex = DecoratorEngine::getSavedPrefabs().empty() ? -1 : 0;

    this->setTitle("Auto Decorator - Prefabs & Estilos");

    auto winSize = m_mainLayer->getContentSize();
    auto* menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(menu);

    m_styleLabel = CCLabelBMFont::create("", "goldFont.fnt");
    m_styleLabel->setScale(0.52f);
    m_styleLabel->setPosition({ winSize.width / 2.f, winSize.height - 46.f });
    m_mainLayer->addChild(m_styleLabel);

    CCSize listSize = { 210.f, 165.f };
    CCPoint listCenter = { 122.f, 145.f };

    auto* listBg = CCScale9Sprite::create("square02b_001.png");
    listBg->setColor({ 0, 0, 0 });
    listBg->setOpacity(110);
    listBg->setContentSize(listSize);
    listBg->setPosition(listCenter);
    m_mainLayer->addChild(listBg);

    m_scroll = ScrollLayer::create(listSize);
    m_scroll->ignoreAnchorPointForPosition(false);
    m_scroll->setAnchorPoint({ 0.5f, 0.5f });
    m_scroll->setPosition(listCenter);
    m_scroll->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setGap(4.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoGrowAxis(listSize.height)
    );
    m_mainLayer->addChild(m_scroll);

    auto* borders = ListBorders::create();
    borders->setContentSize(listSize);
    borders->setPosition(listCenter);
    m_mainLayer->addChild(borders);

    auto addToggle = [&](char const* label, bool initial, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ 252.f, y });
        menu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.38f);
        lbl->setPosition({ 272.f, y });
        m_mainLayer->addChild(lbl);
    };

    addToggle("Glow y Blending", m_config.useGlow, 198.f, [this](bool v) { m_config.useGlow = v; });
    addToggle("Relieve 3D / Bevel", m_config.use3DBevel, 168.f, [this](bool v) { m_config.use3DBevel = v; });
    addToggle("Triggers (Color/Pulse)", m_config.generateTriggers, 138.f, [this](bool v) { m_config.generateTriggers = v; });
    addToggle("Todo el Nivel", m_config.decorateWholeLevel, 108.f, [this](bool v) { m_config.decorateWholeLevel = v; });

    auto* delSpr = ButtonSprite::create("Borrar Prefab", 110, true, "bigFont.fnt", "GJ_button_06.png", 24.f, 0.42f);
    m_deleteBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this](CCObject*) {
        if (m_selectedPrefabIndex >= 0 && DecoratorEngine::deletePrefab(m_selectedPrefabIndex)) {
            auto const& prefabs = DecoratorEngine::getSavedPrefabs();
            m_selectedPrefabIndex = prefabs.empty() ? -1 : 0;
            this->rebuildList();
            this->updateStyleUI();
            Notification::create("Prefab eliminado", NotificationIcon::Info)->show();
        }
    });
    m_deleteBtn->setPosition({ 330.f, 74.f });
    menu->addChild(m_deleteBtn);

    // Botones inferiores
    auto* decoSpr = ButtonSprite::create("Decorar", 95, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.62f);
    auto* decoBtn = CCMenuItemExt::createSpriteExtra(decoSpr, [this](CCObject*) {
        int count = 0;
        std::string appliedName = m_config.name;
        if (m_selectedPrefabIndex >= 0) {
            auto const& prefabs = DecoratorEngine::getSavedPrefabs();
            if (m_selectedPrefabIndex < static_cast<int>(prefabs.size())) {
                appliedName = prefabs[m_selectedPrefabIndex].name;
            }
            count = DecoratorEngine::stampPrefab(m_editorUI, m_selectedPrefabIndex, m_config);
        } else {
            count = DecoratorEngine::decorate(m_editorUI, m_config);
        }

        if (count == 0) {
            FLAlertLayer::create("Auto Decorator", "Selecciona bloques primero o activa 'Todo el Nivel'.", "OK")->show();
        } else {
            Notification::create(fmt::format("{} aplicado ({} objetos)", appliedName, count), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    decoBtn->setPosition({ 105.f, 28.f });
    menu->addChild(decoBtn);

    auto* capSpr = ButtonSprite::create("Capturar Deco", 115, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.43f);
    auto* capBtn = CCMenuItemExt::createSpriteExtra(capSpr, [this](CCObject*) {
        int count = DecoratorEngine::capturePrefabFromSelection(m_editorUI);
        if (count == 0) {
            FLAlertLayer::create("Capturar Deco", "Selecciona una estructura decorada primero (los bloques con hitbox se ignoran).", "OK")->show();
        } else {
            auto const& prefabs = DecoratorEngine::getSavedPrefabs();
            m_selectedPrefabIndex = static_cast<int>(prefabs.size()) - 1;
            this->rebuildList();
            this->updateStyleUI();
            Notification::create(fmt::format("Prefab guardado ({} objetos reales)", count), NotificationIcon::Success)->show();
        }
    });
    capBtn->setPosition({ 220.f, 28.f });
    menu->addChild(capBtn);

    auto* copySpr = ButtonSprite::create("Copiar Texto", 105, true, "bigFont.fnt", "GJ_button_04.png", 30.f, 0.42f);
    auto* copyBtn = CCMenuItemExt::createSpriteExtra(copySpr, [this](CCObject*) {
        int count = DecoratorEngine::exportTemplateToClipboard(m_editorUI);
        if (count == 0) {
            FLAlertLayer::create("Copiar Texto", "Selecciona un tramo decorado primero.", "OK")->show();
        } else {
            Notification::create(fmt::format("Copiados {} objetos al portapapeles", count), NotificationIcon::Success)->show();
        }
    });
    copyBtn->setPosition({ 340.f, 28.f });
    menu->addChild(copyBtn);

    this->rebuildList();
    this->updateStyleUI();
    return true;
}

void DecoratorPopup::rebuildList() {
    m_scroll->m_contentLayer->removeAllChildrenWithCleanup(true);
    float rowW = 210.f;

    auto addRow = [&](ccColor3B c1, ccColor3B c2, ccColor3B c3, std::string const& title, bool isPrefab, int index) {
        auto* rowNode = CCNode::create();
        rowNode->setContentSize({ rowW, 26.f });

        auto* rowMenu = CCMenu::create();
        rowMenu->setPosition({ 0.f, 0.f });
        rowMenu->setContentSize(rowNode->getContentSize());
        rowNode->addChild(rowMenu);

        auto* rowBg = CCScale9Sprite::create(isPrefab ? "GJ_button_02.png" : "GJ_button_04.png");
        rowBg->setContentSize({ rowW - 12.f, 24.f });

        auto* btn = CCMenuItemExt::createSpriteExtra(rowBg, [this, isPrefab, index](CCObject*) {
            if (isPrefab) {
                m_selectedPrefabIndex = index;
            } else {
                bool prevGlow = m_config.useGlow;
                bool prevTriggers = m_config.generateTriggers;
                bool prevWhole = m_config.decorateWholeLevel;
                bool prev3D = m_config.use3DBevel;
                m_config = getPresetByIndex(index);
                m_config.useGlow = prevGlow;
                m_config.generateTriggers = prevTriggers;
                m_config.decorateWholeLevel = prevWhole;
                m_config.use3DBevel = prev3D;
                m_selectedPrefabIndex = -1;
            }
            this->updateStyleUI();
        });
        btn->setPosition({ rowW / 2.f, 13.f });
        rowMenu->addChild(btn);

        auto addSwatch = [&](ccColor3B c, float x) {
            auto* sq = CCSprite::create("square02b_001.png");
            sq->setColor(c);
            sq->setScale(0.10f);
            sq->setPosition({ x, 12.f });
            rowBg->addChild(sq);
        };
        addSwatch(c1, 14.f);
        addSwatch(c2, 26.f);
        addSwatch(c3, 38.f);

        auto* nameLbl = CCLabelBMFont::create(title.c_str(), "bigFont.fnt");
        nameLbl->setAnchorPoint({ 0.f, 0.5f });
        nameLbl->setScale(0.30f);
        nameLbl->limitLabelWidth(138.f, 0.30f, 0.14f);
        nameLbl->setPosition({ 48.f, 12.f });
        rowBg->addChild(nameLbl);

        m_scroll->m_contentLayer->addChild(rowNode);
    };

    // Primero los Prefabs reales capturados por el usuario
    auto const& prefabs = DecoratorEngine::getSavedPrefabs();
    for (size_t i = 0; i < prefabs.size(); ++i) {
        auto const& p = prefabs[i];
        addRow(p.previewColor1, p.previewColor2, p.previewGlow, fmt::format("[P] {} ({})", p.name, p.objects.size()), true, static_cast<int>(i));
    }

    // Luego los estilos base
    auto const& presets = getAllStylePresets();
    for (size_t i = 0; i < presets.size(); ++i) {
        auto const& p = presets[i];
        addRow(p.primaryColor, p.secondaryColor, p.glowColor, fmt::format("{}. {}", i + 1, p.name), false, static_cast<int>(i));
    }

    m_scroll->m_contentLayer->updateLayout();
    m_scroll->moveToTop();
}

void DecoratorPopup::updateStyleUI() {
    auto const& prefabs = DecoratorEngine::getSavedPrefabs();
    if (m_selectedPrefabIndex >= 0 && m_selectedPrefabIndex < static_cast<int>(prefabs.size())) {
        auto const& p = prefabs[m_selectedPrefabIndex];
        m_styleLabel->setString(fmt::format("Prefab: {} ({} obj)", p.name, p.objects.size()).c_str());
        if (m_deleteBtn) m_deleteBtn->setVisible(true);
    } else {
        m_styleLabel->setString(fmt::format("Estilo: {}", m_config.name).c_str());
        if (m_deleteBtn) m_deleteBtn->setVisible(false);
    }
}
