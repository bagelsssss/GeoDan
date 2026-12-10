#include "DanButtonHelper.hpp"
#include "GeoDanPopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;

// 1. Online / Custom Level Page (Screenshot 3: top-right left of list button)
class $modify(GeoDanLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("geodan-menu"_spr);
        menu->setPosition({winSize.width - 120.f, winSize.height - 34.f});
        this->addChild(menu, 15);

        auto btn = geodan::ui::createDanTriangleButton(
            this,
            menu_selector(GeoDanLevelInfoLayer::onOpenGeoDan)
        );
        btn->setID("geodan-btn"_spr);
        menu->addChild(btn);

        return true;
    }

    void onOpenGeoDan(CCObject*) {
        if (!m_level) return;
        if (auto popup = geodan::ui::GeoDanPopup::create(m_level)) {
            popup->show();
        }
    }
};

// 2. Main RobTop Levels Carousel (Screenshot 1: top-left below Back button)
class $modify(GeoDanLevelSelectLayer, LevelSelectLayer) {
    bool init(int page) {
        if (!LevelSelectLayer::init(page)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("geodan-select-menu"_spr);
        menu->setPosition({32.f, winSize.height - 70.f});
        this->addChild(menu, 15);

        auto btn = geodan::ui::createDanTriangleButton(
            this,
            menu_selector(GeoDanLevelSelectLayer::onOpenGeoDan)
        );
        btn->setID("geodan-select-btn"_spr);
        menu->addChild(btn);

        return true;
    }

    void onOpenGeoDan(CCObject*) {
        GJGameLevel* currentLevel = nullptr;
        if (m_scrollLayer && m_scrollLayer->m_dynamicObjects) {
            const int idx = m_scrollLayer->m_page;
            if (idx >= 0 && idx < static_cast<int>(m_scrollLayer->m_dynamicObjects->count())) {
                currentLevel = typeinfo_cast<GJGameLevel*>(
                    m_scrollLayer->m_dynamicObjects->objectAtIndex(idx)
                );
            }
        }
        if (!currentLevel && m_scrollLayer) {
            // Fallback to GameLevelManager main level lookup (1-indexed)
            currentLevel = GameLevelManager::sharedState()->getMainLevel(
                m_scrollLayer->m_page + 1,
                false
            );
        }

        if (currentLevel) {
            if (auto popup = geodan::ui::GeoDanPopup::create(currentLevel)) {
                popup->show();
            }
        }
    }
};

// 3. In-Level Pause Screen (Screenshot 2: top-left below icon button)
class $modify(GeoDanPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("geodan-pause-menu"_spr);
        menu->setPosition({34.f, winSize.height - 78.f});
        this->addChild(menu, 15);

        auto btn = geodan::ui::createDanTriangleButton(
            this,
            menu_selector(GeoDanPauseLayer::onOpenGeoDan)
        );
        btn->setID("geodan-pause-btn"_spr);
        menu->addChild(btn);
    }

    void onOpenGeoDan(CCObject*) {
        auto playLayer = PlayLayer::get();
        if (!playLayer || !playLayer->m_level) return;

        if (auto popup = geodan::ui::GeoDanPopup::create(playLayer->m_level)) {
            popup->show();
        }
    }
};
