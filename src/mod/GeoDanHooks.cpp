#include "../core/GeoDanEngine.hpp"
#include "DanButtonHelper.hpp"
#include "GeoDanPopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSelectLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <algorithm>
#include <fmt/format.h>

using namespace geode::prelude;

namespace {

std::string resolveLevelAudioPath(GJGameLevel* level) {
    if (!level) return "";
    if (level->m_songID > 0) {
        std::string customPath = MusicDownloadManager::sharedState()->pathForSong(level->m_songID);
        if (!customPath.empty()) {
            return customPath;
        }
    }
    std::string trackFile = LevelTools::getAudioFileName(level->m_audioTrack);
    if (!trackFile.empty()) {
        std::string full = CCFileUtils::sharedFileUtils()->fullPathForFilename(trackFile.c_str(), false);
        if (!full.empty() && full != trackFile) {
            return full;
        }
    }
    return "";
}

} // namespace

// 1. Online / Custom Level Page (with Stage 9 Inline Dan & OD Badge + Auto-Analyze setting)
class $modify(GeoDanLevelInfoLayer, LevelInfoLayer) {
    struct Fields {
        CCSprite* inlineBadge = nullptr;
        CCLabelBMFont* inlineLabel = nullptr;
        bool startedAutoAnalysis = false;
    };

    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("geodan-menu"_spr);
        menu->setPosition({winSize.width - 108.f, winSize.height - 34.f});
        this->addChild(menu, 15);

        auto btn = geodan::ui::createDanTriangleButton(
            this,
            menu_selector(GeoDanLevelInfoLayer::onOpenGeoDan)
        );
        btn->setID("geodan-btn"_spr);
        menu->addChild(btn);

        if (Mod::get()->getSettingValue<bool>("show-inline-badge")) {
            auto badge = CCSprite::create("01_1_mm.png"_spr);
            if (badge) {
                badge->setScale(24.f / std::max(1.f, badge->getContentWidth()));
                badge->setPosition({winSize.width - 142.f, winSize.height - 28.f});
                badge->setOpacity(110);
                badge->setID("geodan-inline-badge"_spr);
                this->addChild(badge, 15);
                m_fields->inlineBadge = badge;
            }

            auto lbl = CCLabelBMFont::create("--", "chatFont.fnt");
            lbl->setScale(0.50f);
            lbl->setPosition({winSize.width - 142.f, winSize.height - 44.f});
            lbl->setID("geodan-inline-label"_spr);
            this->addChild(lbl, 15);
            m_fields->inlineLabel = lbl;
        }

        if (Mod::get()->getSettingValue<bool>("auto-analyze")) {
            this->runBackgroundEvaluation();
        }

        return true;
    }

    void levelDownloadFinished(GJGameLevel* level) {
        LevelInfoLayer::levelDownloadFinished(level);
        if (Mod::get()->getSettingValue<bool>("auto-analyze")) {
            m_fields->startedAutoAnalysis = false;
            this->runBackgroundEvaluation();
        }
    }

    void runBackgroundEvaluation() {
        if (!m_level || m_fields->startedAutoAnalysis) return;
        std::string encoded = m_level->m_levelString;
        if (encoded.empty()) return;

        m_fields->startedAutoAnalysis = true;
        if (m_fields->inlineLabel) {
            m_fields->inlineLabel->setString("...");
        }

        std::string rawLevel = ZipUtils::decompressString(encoded, false, 0);
        if (rawLevel.empty()) rawLevel = encoded;

        geodan::AnalysisRequestOptions opts{};
        opts.audioFilePath = resolveLevelAudioPath(m_level);
        opts.beamWidth = static_cast<uint32_t>(
            std::clamp<int64_t>(Mod::get()->getSettingValue<int64_t>("beam-width"), 32, 256)
        );

        const int64_t lvlId = static_cast<int64_t>(m_level->m_levelID);
        const std::string lvlName = m_level->m_levelName;
        WeakRef<GeoDanLevelInfoLayer> selfRef = this;

        geodan::GeoDanEngine::get().analyzeAsync(
            std::move(rawLevel),
            lvlId,
            lvlName,
            [selfRef](geodan::LevelAnalysisResult res) {
                Loader::get()->queueInMainThread([selfRef, result = std::move(res)]() {
                    if (auto self = selfRef.lock()) {
                        self->applyInlineResult(result);
                    }
                });
            },
            std::move(opts)
        );
    }

    void applyInlineResult(const geodan::LevelAnalysisResult& res) {
        if (!res.dan.isValid) {
            if (m_fields->inlineLabel) {
                m_fields->inlineLabel->setString("N/A");
            }
            return;
        }

        if (m_fields->inlineBadge) {
            std::string spritePath = fmt::format("{}"_spr, res.dan.badgeFilename);
            if (auto tex = CCTextureCache::sharedTextureCache()->addImage(spritePath.c_str(), false)) {
                m_fields->inlineBadge->setTexture(tex);
                m_fields->inlineBadge->setTextureRect({0.f, 0.f, tex->getContentSize().width, tex->getContentSize().height});
                m_fields->inlineBadge->setScale(24.f / std::max(1.f, tex->getContentSize().width));
                m_fields->inlineBadge->setOpacity(255);
            }
        }

        if (m_fields->inlineLabel) {
            m_fields->inlineLabel->setString(
                fmt::format("{:.1f}|{:.1f}", res.dan.danScore, res.gdodcd.overallDemand).c_str()
            );
        }
    }

    void onOpenGeoDan(CCObject*) {
        if (!m_level) return;
        if (auto popup = geodan::ui::GeoDanPopup::create(m_level)) {
            popup->show();
        }
    }
};

// 2. Main RobTop Levels Carousel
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

// 3. In-Level Pause Screen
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


// 4. Custom / Created Level Page (below top-left Back button)
class $modify(GeoDanEditLevelLayer, EditLevelLayer) {
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("geodan-edit-menu"_spr);
        menu->setPosition({32.f, winSize.height - 70.f});
        this->addChild(menu, 15);

        auto btn = geodan::ui::createDanTriangleButton(
            this,
            menu_selector(GeoDanEditLevelLayer::onOpenGeoDan)
        );
        btn->setID("geodan-edit-btn"_spr);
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

// 5. Inside Level Editor Pause Menu (analyzes live editor level string)
class $modify(GeoDanEditorPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorPauseLayer::init(editorLayer)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("geodan-editor-pause-menu"_spr);
        menu->setPosition({34.f, winSize.height - 78.f});
        this->addChild(menu, 15);

        auto btn = geodan::ui::createDanTriangleButton(
            this,
            menu_selector(GeoDanEditorPauseLayer::onOpenGeoDan)
        );
        btn->setID("geodan-editor-pause-btn"_spr);
        menu->addChild(btn);

        return true;
    }

    void onOpenGeoDan(CCObject*) {
        auto editor = m_editorLayer ? m_editorLayer : LevelEditorLayer::get();
        if (!editor || !editor->m_level) return;

        // Sync live unsaved editor objects into m_level before opening GeoDanPopup
        std::string liveStr = editor->getLevelString();
        if (!liveStr.empty()) {
            editor->m_level->m_levelString = liveStr;
        }

        if (auto popup = geodan::ui::GeoDanPopup::create(editor->m_level)) {
            popup->show();
        }
    }
};
