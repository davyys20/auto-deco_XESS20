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
    if (!Popup::init(440.f, 285.f)) return false;

    m_editorUI = ui;
    this->setTitle("Auto Decorator AI (GD 2.2091)");

    auto winSize = m_mainLayer->getContentSize();
    auto* menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    m_mainLayer->addChild(menu);

    auto* hintLbl = CCLabelBMFont::create("Describe el estilo, colores y detalles que quieres:", "goldFont.fnt");
    hintLbl->setScale(0.45f);
    hintLbl->setPosition({ winSize.width / 2.f, winSize.height - 46.f });
    m_mainLayer->addChild(hintLbl);

    m_promptInput = TextInput::create(390.f, "Ej: estilo Nine Circles rojo y negro con glow naranja...", "bigFont.fnt");
    m_promptInput->setPosition({ winSize.width / 2.f, winSize.height - 76.f });
    m_promptInput->setMaxCharCount(300);
    m_mainLayer->addChild(m_promptInput);

    auto addToggle = [&](char const* label, bool initial, float x, float y, std::function<void(bool)> cb) {
        auto* tog = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [cb](CCMenuItemToggler* sender) {
            cb(!sender->isToggled());
        });
        tog->toggle(initial);
        tog->setPosition({ x, y });
        menu->addChild(tog);

        auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
        lbl->setAnchorPoint({ 0.f, 0.5f });
        lbl->setScale(0.36f);
        lbl->setPosition({ x + 20.f, y });
        m_mainLayer->addChild(lbl);
    };

    addToggle("Glow y Blending", m_useGlow, 45.f, 155.f, [this](bool v) { m_useGlow = v; });
    addToggle("Ocultar Layaut", m_hideLayout, 45.f, 120.f, [this](bool v) { m_hideLayout = v; });
    addToggle("Todo el Nivel", m_wholeLevel, 235.f, 155.f, [this](bool v) { m_wholeLevel = v; });
    addToggle("Usar Imagen Ref.", m_useRefImage, 235.f, 120.f, [this](bool v) { m_useRefImage = v; });

    m_statusLabel = CCLabelBMFont::create("Listo. Configura tu API Key en 'API / Imagen'.", "chatFont.fnt");
    m_statusLabel->setScale(0.65f);
    m_statusLabel->setPosition({ winSize.width / 2.f, 75.f });
    m_mainLayer->addChild(m_statusLabel);

    auto* genSpr = ButtonSprite::create("Generar con IA", 130, true, "goldFont.fnt", "GJ_button_01.png", 30.f, 0.58f);
    m_generateBtn = CCMenuItemExt::createSpriteExtra(genSpr, [this](CCObject* sender) {
        this->onGenerateAI(sender);
    });
    m_generateBtn->setPosition({ winSize.width / 2.f - 75.f, 30.f });
    menu->addChild(m_generateBtn);

    auto* cfgSpr = ButtonSprite::create("API / Imagen", 115, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.43f);
    auto* cfgBtn = CCMenuItemExt::createSpriteExtra(cfgSpr, [this](CCObject*) {
        geode::openSettingsPopup(Mod::get());
    });
    cfgBtn->setPosition({ winSize.width / 2.f + 85.f, 30.f });
    menu->addChild(cfgBtn);

    return true;
}

void DecoratorPopup::onGenerateAI(CCObject*) {
    if (m_isBusy) return;

    std::string apiKey = Mod::get()->getSettingValue<std::string>("gemini-api-key");
    if (apiKey.empty()) {
        FLAlertLayer::create(
            "Falta API Key",
            "Toca el boton 'API / Imagen' y pega tu Gemini API Key gratuita de aistudio.google.com.",
            "OK"
        )->show();
        return;
    }

    std::string model = Mod::get()->getSettingValue<std::string>("gemini-model");
    if (model.empty()) model = "gemini-2.5-flash";

    std::string err;
    std::string payload = DecoratorEngine::buildAIPayload(
        m_editorUI,
        m_promptInput->getString(),
        m_useGlow,
        m_useRefImage,
        m_wholeLevel,
        err
    );

    if (payload.empty()) {
        FLAlertLayer::create("Auto Decorator AI", err, "OK")->show();
        return;
    }

    m_isBusy = true;
    m_statusLabel->setString("Generando decoracion con IA, espera...");

    std::string url = fmt::format(
        "https://generativelanguage.googleapis.com/v1beta/models/{}:generateContent?key={}",
        model, apiKey
    );

    auto req = web::WebRequest();
    req.header("Content-Type", "application/json");
    req.bodyString(payload);
    req.timeout(std::chrono::seconds(45));

    m_aiTask.spawn(
        "Auto Decorator AI",
        req.post(url),
        [this](web::WebResponse res) {
            m_isBusy = false;
            if (!res.ok()) {
                m_statusLabel->setString(fmt::format("Error HTTP {}", res.code()).c_str());
                FLAlertLayer::create("Error de IA", res.string().unwrapOr("No se pudo conectar a Gemini."), "OK")->show();
                return;
            }

            std::string body = res.string().unwrapOr("");
            std::string applyErr;
            int count = DecoratorEngine::applyAIResponse(
                m_editorUI, body, m_hideLayout, m_useGlow, m_wholeLevel, applyErr
            );

            if (count <= 0) {
                m_statusLabel->setString("Error al aplicar respuesta");
                FLAlertLayer::create("Auto Decorator AI", applyErr, "OK")->show();
            } else {
                Notification::create(fmt::format("IA creo {} objetos decorativos", count), NotificationIcon::Success)->show();
                this->onClose(nullptr);
            }
        }
    );
}
