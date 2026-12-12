#pragma once

#include "../core/GeoDanEngine.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <optional>
#include <string>

namespace geodan::ui {

class GeoDanPopup : public geode::Popup {
protected:
    GJGameLevel* m_level = nullptr;
    cocos2d::CCNode* m_leftContent = nullptr;
    cocos2d::CCNode* m_rightContent = nullptr;
    cocos2d::CCLayerColor* m_scrollThumb = nullptr;
    geode::ScrollLayer* m_skillScroll = nullptr;

    // Live analysis debug preview & hover tooltip nodes
    cocos2d::CCClippingNode* m_liveClipNode = nullptr;
    cocos2d::CCDrawNode* m_liveGraphNode = nullptr;
    cocos2d::CCDrawNode* m_hoverDrawNode = nullptr;
    cocos2d::CCLayerColor* m_hoverTooltipBg = nullptr;
    cocos2d::CCLabelBMFont* m_hoverTooltipLbl = nullptr;
    cocos2d::CCLabelBMFont* m_liveStatusLbl = nullptr;
    cocos2d::CCLabelBMFont* m_timeAnalyzeLbl = nullptr;
    std::vector<double> m_activeGraphSeries;
    double m_activeGraphMax = 1.0;
    double m_activeGraphDurationSec = 0.0;

    std::optional<LevelAnalysisResult> m_currentResult;
    gdodcd::SkillsetId m_selectedGraphSkill = gdodcd::SkillsetId::Overall;

    // Graph display toggles. Gamemode lines (cube) and skillset lines (trophy) cannot both be off.
    bool m_showGamemodeLines = true;
    bool m_showSkillsetLines = true;
    bool m_barGraph = false;
    bool m_showAverage = false;

    bool m_isAnalyzing = false;
    float m_analyzeElapsedSec = 0.f;

    bool init(GJGameLevel* level);
    void update(float dt) override;

    void rebuildContent(const std::optional<LevelAnalysisResult>& optResult);
    void onAnalyzeClicked(cocos2d::CCObject* sender);
    void onInfoClicked(cocos2d::CCObject* sender);
    void onGamemodesClicked(cocos2d::CCObject* sender);
    void onSkillsetGraphSelected(cocos2d::CCObject* sender);
    void onCubeToggleClicked(cocos2d::CCObject* sender);
    void onTrophyToggleClicked(cocos2d::CCObject* sender);
    void onAverageToggleClicked(cocos2d::CCObject* sender);
    void onGraphStyleToggleClicked(cocos2d::CCObject* sender);

    static std::string extractDecompressedLevelString(GJGameLevel* level);
    static std::string resolveLevelAudioPath(GJGameLevel* level);

public:
    static GeoDanPopup* create(GJGameLevel* level);
};

} // namespace geodan::ui
