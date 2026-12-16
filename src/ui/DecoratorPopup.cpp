#include "DecoratorPopup.hpp"
#include "../core/DecoratorEngine.hpp"
#include <Geode/ui/ScrollLayer.hpp>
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

    // --- LISTA DESLIZABLE DE 50 ESTILOS BIEN ENCUADRADA ---
    CCSize listSize = { 205.f, 170.f };
    CCPoint listCenter = { 120.f, 142.f };

    auto* listBg = CCScale9Sprite::create("square02b_001.png");
    listBg->setColor({ 0, 0, 0 });
    listBg->setOpacity(110);
    listBg->setContentSize(listSize);
    listBg->setPosition(listCenter);
    m_mainLayer->addChild(listBg);

    auto* scroll = ScrollLayer::create(listSize);
    scroll->ignoreAnchorPointForPosition(false);
    scroll->setAnchorPoint({ 0.5f, 0.5f });
    scroll->setPosition(listCenter);
    scroll->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setGap(4.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoGrowAxis(listSize.height)
    );
    m_mainLayer->addChild(scroll);

    auto* borders = ListBorders::create();
    borders->setContentSize(listSize);
    borders->setPosition(listCenter);
    m_mainLayer->addChild(borders);

    auto const& presets = getAllStylePresets();
    for (size_t i = 0; i < presets.size(); ++i) {
        auto const& p = presets[i];

        auto* rowNode = CCNode::create();
        rowNode->setContentSize({ listSize.width, 26.f });

        auto* rowMenu = CCMenu::create();
        rowMenu->setPosition({ 0.f, 0.f });
        rowMenu->setContentSize(rowNode->getContentSize());
        rowNode->addChild(rowMenu);

        auto* rowBg = CCScale9Sprite::create("GJ_button_04.png");
        rowBg->setContentSize({ listSize.width - 12.f, 24.f });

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
        btn->setPosition({ listSize.width / 2.f, 13.f });
        rowMenu->addChild(btn);

        auto addSwatch = [&](ccColor3B c, float x) {
            auto* sq = CCSprite::create("square02b_001.png");
            sq->setColor(c);
            sq->setScale(0.10f);
            sq->setPosition({ x, 12.f });
            rowBg->addChild(sq);
        };
        addSwatch(p.primaryColor, 14.f);
        addSwatch(p.secondaryColor, 26.f);
        addSwatch(p.glowColor, 38.f);

        auto* nameLbl = CCLabelBMFont::create(fmt::format("{}. {}", i + 1, p
