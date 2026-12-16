#include "DecoratorPopup.hpp"
#include "../core/DecoratorEngine.hpp"
#include <Geode/ui/GeodeUI.hpp>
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
    if (!Popup::init(440.f, 290.f)) return false;

    m_editorUI = ui;
    this->setTitle("Auto Decorator - Image2GD + Modulos");

    auto winSize = m_mainLayer->getContentSize();
    auto* topMenu = CCMenu::create();
    topMenu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(topMenu);

    // Pestañas superiores
    auto* tabImgSpr = ButtonSprite::create("Image2GD (Arte)", 135, true, "bigFont.fnt", "GJ_button_02.png", 26.f, 0.42f);
    auto* tabImgBtn = CCMenuItemExt::createSpriteExtra(tabImgSpr, [this](CCObject*) { this->switchTab(0); });
    tabImgBtn->setPosition({ winSize.width / 2.f - 78.f, winSize.height - 48.f });
    topMenu->addChild(tabImgBtn);

    auto* tabModSpr = ButtonSprite::create("Modulos Reales", 135, true, "bigFont.fnt", "GJ_button_04.png", 26.f, 0.42f);
    auto* tabModBtn = CCMenuItemExt::createSpriteExtra(tabModSpr, [this](CCObject*) { this->switchTab(1); });
    tabModBtn->setPosition({ winSize.width / 2.f + 78.f, winSize.height - 48.f });
    topMenu->addChild(tabModBtn);

    // =========================================================
    // PANEL 0: IMAGE2GD
    // =========================================================
    m_tabImageNode = CCNode::create();
    m_tabImageNode->setContentSize(winSize);
    m_mainLayer->addChild(m_tabImageNode);

    auto* imgMenu = CCMenu::create();
    imgMenu->setPosition({ 0.f, 0.f });
    m_tabImageNode->addChild(imgMenu);

    m_imgCountLbl = CCLabelBMFont::create("", "goldFont.fnt");
    m_imgCountLbl->setScale(0.55f);
    m_imgCountLbl->setPosition({ 135.f, 195.f });
    m_tabImageNode->addChild(m_imgCountLbl);

    auto* lessObj = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("-", 28, true, "bigFont.fnt", "GJ_button_04.png", 24.f, 0.6f), [this](CCObject*) {
        m_imgMaxObjs = std::max(80, m_imgMaxObjs - 80);
        this->refreshLabels();
    });
    lessObj->setPosition({ 55.f, 195.f });
    imgMenu->addChild(lessObj);

    auto* moreObj = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("+", 28, true, "bigFont.fnt", "GJ_button_04.png", 24.f, 0.6f), [this](CCObject*) {
        m_imgMaxObjs = std::min(800, m_imgMaxObjs + 80);
        this->refreshLabels();
    });
    moreObj->setPosition({ 215.f, 195.f });
    imgMenu->addChild(moreObj);

    m_imgWidthLbl = CCLabelBMFont::create("", "goldFont.fnt");
    m_imgWidthLbl->setScale(0.55f);
    m_imgWidthLbl->setPosition({ 135.f, 152.f });
    m_tabImageNode->addChild(m_imgWidthLbl);

    auto* lessW = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("-", 28, true, "bigFont.fnt", "GJ_button_04.png", 24.f, 0.6f), [this](CCObject*) {
        m_imgWidthBlocks = std::max(2.f, m_imgWidthBlocks - 1.f);
        this->refreshLabels();
    });
    lessW->setPosition({ 55.f, 152.f });
    imgMenu->addChild(lessW);

    auto* moreW = CCMenuItemExt::createSpriteExtra(ButtonSprite::create("+", 28, true, "bigFont.fnt", "GJ_button_04.png", 24.f, 0.6f), [this](CCObject*) {
        m_imgWidthBlocks = std::min(20.f, m_imgWidthBlocks + 1.f);
        this->refreshLabels();
    });
    moreW->setPosition({ 215.f, 152.f });
    imgMenu->addChild(moreW);

    auto addImgToggle = [&](char const* label, bool initial, float x, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ x, y });
        imgMenu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.35f);
        lbl->setPosition({ x + 20.f, y });
        m_tabImageNode->addChild(lbl);
    };

    addImgToggle("Ignorar Fondo Negro", m_ignoreBlackBg, 255.f, 195.f, [this](bool v) { m_ignoreBlackBg = v; });
    addImgToggle("Mezclar Glow (1888)", m_addGlowPass, 255.f, 152.f, [this](bool v) { m_addGlowPass = v; });

    auto* pickSpr = ButtonSprite::create("Elegir Imagen", 130, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.44f);
    auto* pickBtn = CCMenuItemExt::createSpriteExtra(pickSpr, [this](CCObject*) {
        geode::openSettingsPopup(Mod::get());
    });
    pickBtn->setPosition({ winSize.width / 2.f - 85.f, 34.f });
    imgMenu->addChild(pickBtn);

    auto* convSpr = ButtonSprite::create("Convertir Imagen", 145, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.55f);
    auto* convBtn = CCMenuItemExt::createSpriteExtra(convSpr, [this](CCObject*) {
        std::string err;
        int count = DecoratorEngine::convertImageToGD(m_editorUI, m_imgMaxObjs, m_imgWidthBlocks, m_ignoreBlackBg, m_addGlowPass, err);
        if (count <= 0) {
            FLAlertLayer::create("Image2GD", err, "OK")->show();
        } else {
            Notification::create(fmt::format("Imagen convertida ({} objetos)", count), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    convBtn->setPosition({ winSize.width / 2.f + 85.f, 34.f });
    imgMenu->addChild(convBtn);

    // =========================================================
    // PANEL 1: MODULOS REALES
    // =========================================================
    m_tabModNode = CCNode::create();
    m_tabModNode->setContentSize(winSize);
    m_mainLayer->addChild(m_tabModNode);

    auto* modMenu = CCMenu::create();
    modMenu->setPosition({ 0.f, 0.f });
    m_tabModNode->addChild(modMenu);

    float slotYs[3] = { 198.f, 158.f, 118.f };
    char const* slotBtnTitles[3] = { "Capturar Relleno", "Capturar Borde", "Capturar Adorno" };

    for (int s = 0; s < 3; ++s) {
        auto* capSpr = ButtonSprite::create(slotBtnTitles[s], 130, true, "bigFont.fnt", "GJ_button_02.png", 26.f, 0.38f);
        auto* capBtn = CCMenuItemExt::createSpriteExtra(capSpr, [this, s](CCObject*) {
            int n = DecoratorEngine::captureModule(m_editorUI, s);
            if (n <= 0) {
                FLAlertLayer::create("Capturar Modulo", "Selecciona una pieza decorada pequena primero (30x30).", "OK")->show();
            } else {
                this->refreshLabels();
                Notification::create(fmt::format("Guardado ({} objetos)", n), NotificationIcon::Success)->show();
            }
        });
        capBtn->setPosition({ 95.f, slotYs[s] });
        modMenu->addChild(capBtn);

        m_slotLabels[s] = CCLabelBMFont::create("", "bigFont.fnt");
        m_slotLabels[s]->setAnchorPoint({ 0.f, 0.5f });
        m_slotLabels[s]->setScale(0.35f);
        m_slotLabels[s]->limitLabelWidth(235.f, 0.35f, 0.15f);
        m_slotLabels[s]->setPosition({ 172.f, slotYs[s] });
        m_tabModNode->addChild(m_slotLabels[s]);
    }

    auto addModToggle = [&](char const* label, bool initial, float x, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.65f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ x, y });
        modMenu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.32f);
        lbl->setPosition({ x + 18.f, y });
        m_tabModNode->addChild(lbl);
    };

    addModToggle("Ocultar Layaut", m_hideLayout, 42.f, 75.f, [this](bool v) { m_hideLayout = v; });
    addModToggle("Glow ON", m_useGlow, 175.f, 75.f, [this](bool v) { m_useGlow = v; });
    addModToggle("Todo Nivel", m_wholeLevel, 290.f, 75.f, [this](bool v) { m_wholeLevel = v; });

    auto* decModSpr = ButtonSprite::create("Decorar Layout (Modulos)", 200, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.52f);
    auto* decModBtn = CCMenuItemExt::createSpriteExtra(decModSpr, [this](CCObject*) {
        int n = DecoratorEngine::decorateWithModules(m_editorUI, m_hideLayout, m_useGlow, m_wholeLevel);
        if (n <= 0) {
            FLAlertLayer::create("Modulos", "Captura al menos 1 modulo y selecciona bloques de tu layout.", "OK")->show();
        } else {
            Notification::create(fmt::format("Decorado con {} objetos reales", n), NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    });
    decModBtn->setPosition({ winSize.width / 2.f, 32.f });
    modMenu->addChild(decModBtn);

    this->refreshLabels();
    this->switchTab(0);
    return true;
}

void DecoratorPopup::switchTab(int tab) {
    m_activeTab = tab;
    m_tabImageNode->setVisible(tab == 0);
    m_tabModNode->setVisible(tab == 1);
}

void DecoratorPopup::refreshLabels() {
    m_imgCountLbl->setString(fmt::format("Piezas: {}", m_imgMaxObjs).c_str());
    m_imgWidthLbl->setString(fmt::format("Ancho: {} bloq.", static_cast<int>(m_imgWidthBlocks)).c_str());
    for (int s = 0; s < 3; ++s) {
        if (m_slotLabels[s]) m_slotLabels[s]->setString(DecoratorEngine::getModuleLabel(s).c_str());
    }
}
