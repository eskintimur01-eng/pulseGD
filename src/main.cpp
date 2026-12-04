#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <algorithm>
#include <cmath>
#include <fmt/format.h>

using namespace geode::prelude;

class $modify(PulsePauseLayer, PauseLayer) {
    void onPulseSettings(CCObject*) {
        geode::openSettingsPopup(Mod::get());
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto btnSprite = CircleButtonSprite::createWithSpriteFrameName(
            "GJ_optionsBtn02_001.png",
            0.85f,
            CircleBaseColor::Cyan,
            CircleBaseSize::Small
        );

        auto pulseBtn = CCMenuItemSpriteExtra::create(
            btnSprite,
            this,
            menu_selector(PulsePauseLayer::onPulseSettings)
        );
        pulseBtn->setID("pulsegd-settings-btn"_spr);

        if (auto rightMenu = this->getChildByID("right-button-menu")) {
            rightMenu->addChild(pulseBtn);
            rightMenu->updateLayout();
        } else {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto fallbackMenu = CCMenu::create();
            fallbackMenu->setID("pulsegd-fallback-menu"_spr);
            fallbackMenu->setPosition({winSize.width - 36.f, 36.f});
            fallbackMenu->addChild(pulseBtn);
            this->addChild(fallbackMenu);
        }
    }
};

class $modify(PulsePlayLayer, PlayLayer) {
    struct Fields {
        CCNode* m_hudContainer = nullptr;
        CCScale9Sprite* m_hudBg = nullptr;
        CCLabelBMFont* m_hudLabel = nullptr;
        float m_runTime = 0.f;
        int m_sessionAttempts = 0;
    };

    void updatePulseHudLayout() {
        auto f = m_fields.self();
        if (!f->m_hudContainer || !f->m_hudBg || !f->m_hudLabel) return;

        bool showHud = Mod::get()->getSettingValue<bool>("show-hud");
        bool cleanMode = Mod::get()->getSettingValue<bool>("clean-mode");

        if (!showHud || cleanMode) {
            f->m_hudContainer->setVisible(false);
            return;
        }

        f->m_hudContainer->setVisible(true);

        float scale = static_cast<float>(Mod::get()->getSettingValue<double>("hud-scale"));
        int opacity = static_cast<int>(Mod::get()->getSettingValue<int64_t>("hud-opacity"));
        GLubyte clampedOpacity = static_cast<GLubyte>(std::clamp(opacity, 40, 240));

        f->m_hudContainer->setScale(scale);
        f->m_hudBg->setOpacity(clampedOpacity);

        // Приводим шрифт к единому базовому масштабу перед расчётом рамки
        f->m_hudLabel->setScale(1.f);
        CCSize rawTextSize = f->m_hudLabel->getContentSize();

        // Отступы вокруг текста, чтобы рамка никогда не прилипала и не наезжала на буквы
        float padX = 20.f;
        float padY = 12.f;

        float bgWidth = std::max(rawTextSize.width + padX, 96.f);
        float bgHeight = std::max(rawTextSize.height + padY, 24.f);

        // В m_hudContainer точка отсчёта (0, 0) — верхний левый угол контейнера
        // Поэтому уходим вправо по X и вниз по Y (отрицательное значение)
        float centerX = bgWidth * 0.5f;
        float centerY = -(bgHeight * 0.5f);

        f->m_hudBg->setContentSize({bgWidth, bgHeight});
        f->m_hudBg->setPosition({centerX, centerY});

        f->m_hudLabel->setPosition({centerX, centerY + 1.f});
    }

    void applyCleanModeToVanillaHud() {
        bool cleanMode = Mod::get()->getSettingValue<bool>("clean-mode");

        const char* vanillaIds[] = {
            "progress-bar",
            "percentage-label",
            "attempt-label",
            "best-label"
        };

        for (const char* id : vanillaIds) {
            if (auto node = this->getChildByID(id)) {
                node->setVisible(!cleanMode);
            }
        }
    }

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }

        auto f = m_fields.self();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        f->m_hudContainer = CCNode::create();
        f->m_hudContainer->setID("pulsegd-hud"_spr);
        f->m_hudContainer->setContentSize({0.f, 0.f});
        f->m_hudContainer->setAnchorPoint({0.f, 1.f});
        f->m_hudContainer->setPosition({14.f, winSize.height - 14.f});
        f->m_hudContainer->setZOrder(100);
        this->addChild(f->m_hudContainer);

        f->m_hudBg = CCScale9Sprite::create("square02b_001.png");
        f->m_hudBg->setID("pulsegd-hud-bg"_spr);
        f->m_hudBg->setColor({12, 16, 26});
        f->m_hudBg->setAnchorPoint({0.5f, 0.5f});
        f->m_hudContainer->addChild(f->m_hudBg);

        f->m_hudLabel = CCLabelBMFont::create("Try #1  |  0.0s  |  0.0%", "chatFont.fnt");
        f->m_hudLabel->setID("pulsegd-hud-label"_spr);
        f->m_hudLabel->setAnchorPoint({0.5f, 0.5f});
        f->m_hudContainer->addChild(f->m_hudLabel);

        f->m_sessionAttempts = 1;
        f->m_runTime = 0.f;

        this->applyCleanModeToVanillaHud();
        this->updatePulseHudLayout();

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();

        auto f = m_fields.self();
        f->m_runTime = 0.f;
        f->m_sessionAttempts++;

        this->applyCleanModeToVanillaHud();
        this->updatePulseHudLayout();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto f = m_fields.self();
        if (!f->m_hudLabel || !f->m_hudContainer || !f->m_hudBg) return;

        // Защита от некорректных скачков dt при паузах или просадках
        float safeDt = std::clamp(dt, 0.f, 0.25f);
        if (m_player1 && !m_player1->m_isDead && !m_hasCompletedLevel) {
            f->m_runTime += safeDt;
        }

        if (f->m_hudContainer->isVisible()) {
            float rawPercent = this->getCurrentPercent();
            float percent = std::isfinite(rawPercent) ? std::clamp(rawPercent, 0.f, 100.f) : 0.f;

            std::string text = fmt::format(
                "Try #{}  |  {:.1f}s  |  {:.1f}%",
                f->m_sessionAttempts,
                f->m_runTime,
                percent
            );
            f->m_hudLabel->setString(text.c_str());
            this->updatePulseHudLayout();
        }
    }
};