#pragma once

#include "../core/GeoDanEngine.hpp"
#include <Geode/Geode.hpp>
#include <algorithm>
#include <string>

namespace geodan::ui {

inline std::string resolveLevelAudioPath(GJGameLevel* level) {
    using namespace geode::prelude;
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

inline geodan::AnalysisRequestOptions buildAnalysisRequestOptions(
    GJGameLevel* level,
    bool forceRecompute
) {
    using namespace geode::prelude;
    geodan::AnalysisRequestOptions opts{};
    opts.audioFilePath = resolveLevelAudioPath(level);
    opts.beamWidth = static_cast<uint32_t>(
        std::clamp<int64_t>(Mod::get()->getSettingValue<int64_t>("beam-width"), 32, 256)
    );
    opts.forceRecompute = forceRecompute;
    return opts;
}

// Creates the signature "DAN!" triangle button shown in the UI mockups
inline CCMenuItemSpriteExtra* createDanTriangleButton(
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler selector
) {
    using namespace geode::prelude;

    auto container = CCNode::create();
    container->setContentSize({36.f, 36.f});

    // Crisp vector triangle outline + subtle dark backing
    auto draw = CCDrawNode::create();
    CCPoint tri[3] = {
        {18.f, 33.f},
        {4.f,  11.f},
        {32.f, 11.f}
    };
    draw->drawPolygon(
        tri,
        3,
        ccc4f(0.08f, 0.10f, 0.16f, 0.72f),
        1.6f,
        ccc4f(1.0f, 0.32f, 0.28f, 0.95f)
    );
    container->addChild(draw);

    auto label = CCLabelBMFont::create("DAN!", "bigFont.fnt");
    label->setScale(0.30f);
    label->setColor({255, 110, 95});
    label->setPosition({18.f, 5.5f});
    container->addChild(label);

    auto btn = CCMenuItemSpriteExtra::create(container, target, selector);
    return btn;
}

} // namespace geodan::ui
