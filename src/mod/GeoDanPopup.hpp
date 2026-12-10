#pragma once

#include "../core/GeoDanEngine.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <string>

namespace geodan::ui {

class GeoDanPopup : public geode::Popup {
protected:
    GJGameLevel* m_level = nullptr;
    cocos2d::CCNode* m_leftContent = nullptr;
    cocos2d::CCNode* m_rightContent = nullptr;
    cocos2d::CCLayerColor* m_scrollThumb = nullptr;
    geode::ScrollLayer* m_skillScroll = nullptr;
    bool m_isAnalyzing = false;

    bool init(GJGameLevel* level);
    void update(float dt) override;

    void rebuildContent(const std::optional<LevelAnalysisResult>& optResult);
    void onAnalyzeClicked(cocos2d::CCObject* sender);
    void onInfoClicked(cocos2d::CCObject* sender);

    static std::string extractDecompressedLevelString(GJGameLevel* level);

public:
    static GeoDanPopup* create(GJGameLevel* level);
};

} // namespace geodan::ui
