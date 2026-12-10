#include "GeoDanPopup.hpp"

#include <algorithm>
#include <cmath>
#include <fmt/format.h>
#include <vector>

using namespace geode::prelude;

namespace geodan::ui {

GeoDanPopup* GeoDanPopup::create(GJGameLevel* level) {
    auto ret = new GeoDanPopup();
    if (ret && ret->init(level)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

std::string GeoDanPopup::extractDecompressedLevelString(GJGameLevel* level) {
    if (!level) return "";
    std::string encoded = level->m_levelString;
    if (encoded.empty()) return "";

    std::string raw = ZipUtils::decompressString(encoded, false, 0);
    return raw.empty() ? encoded : raw;
}

bool GeoDanPopup::init(GJGameLevel* level) {
    if (!Popup::init(460.f, 285.f)) {
        return false;
    }

    m_level = level;
    auto winSize = m_mainLayer->getContentSize();

    // Hide default centered title because our custom layout puts the level name
    // inside the left pane and "Main skillset: ..." inside the right pane.
    if (m_title) {
        m_title->setVisible(false);
    }

    // Center vertical divider splitting Left Pane (x: 0..205) and Right Pane (x: 205..460)
    const float splitX = 205.f;
    auto divider = CCLayerColor::create({255, 255, 255, 65}, 1.5f, winSize.height - 24.f);
    divider->setPosition({splitX, 12.f});
    m_mainLayer->addChild(divider, 5);

    // Info "(i)" button at top-right of the left pane
    auto infoMenu = CCMenu::create();
    infoMenu->setPosition({splitX - 18.f, winSize.height - 20.f});
    auto infoSprite = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    infoSprite->setScale(0.65f);
    auto infoBtn = CCMenuItemSpriteExtra::create(
        infoSprite,
        this,
        menu_selector(GeoDanPopup::onInfoClicked)
    );
    infoMenu->addChild(infoBtn);
    m_mainLayer->addChild(infoMenu, 10);

    m_leftContent = CCNode::create();
    m_leftContent->setContentSize({splitX, winSize.height});
    m_leftContent->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_leftContent, 4);

    m_rightContent = CCNode::create();
    m_rightContent->setContentSize({winSize.width - splitX, winSize.height});
    m_rightContent->setPosition({splitX, 0.f});
    m_mainLayer->addChild(m_rightContent, 4);

    // Check if this level already has a cached analysis result
    std::optional<LevelAnalysisResult> cachedResult;
    if (m_level) {
        std::string raw = extractDecompressedLevelString(m_level);
        if (!raw.empty()) {
            uint64_t h = 14695981039346656037ULL;
            for (unsigned char c : raw) {
                h ^= static_cast<uint64_t>(c);
                h *= 1099511628211ULL;
            }
            cachedResult = GeoDanEngine::get().getCached(
                static_cast<int64_t>(m_level->m_levelID),
                h
            );
        }
    }

    this->rebuildContent(cachedResult);
    this->scheduleUpdate();
    return true;
}

void GeoDanPopup::update(float dt) {
    Popup::update(dt);

    // Clamp horizontal scroll bounds so you cannot scroll infinitely past the skillset columns
    if (m_skillScroll && m_scrollThumb && m_skillScroll->m_contentLayer) {
        const float viewW = m_skillScroll->getContentWidth();
        const float contentW = m_skillScroll->m_contentLayer->getContentWidth();
        const float maxScroll = std::max(0.f, contentW - viewW);

        float posX = m_skillScroll->m_contentLayer->getPositionX();
        const float clampedPosX = std::clamp(posX, -maxScroll, 0.f);
        if (posX != clampedPosX) {
            m_skillScroll->m_contentLayer->setPositionX(clampedPosX);
        }

        const float progress = (maxScroll > 0.f)
            ? std::clamp(-clampedPosX / maxScroll, 0.f, 1.f)
            : 0.f;

        const float trackW = 224.f;
        const float thumbW = m_scrollThumb->getContentWidth();
        const float travel = std::max(0.f, trackW - thumbW);
        m_scrollThumb->setPositionX(14.f + progress * travel);
    }
}

void GeoDanPopup::rebuildContent(const std::optional<LevelAnalysisResult>& optResult) {
    m_leftContent->removeAllChildren();
    m_rightContent->removeAllChildren();
    m_skillScroll = nullptr;
    m_scrollThumb = nullptr;

    const float leftW = m_leftContent->getContentWidth();
    const float leftH = m_leftContent->getContentHeight();
    const float rightW = m_rightContent->getContentWidth();
    const float rightH = m_rightContent->getContentHeight();

    // =========================================================================
    // LEFT PANE
    // =========================================================================
    std::string lvlName = m_level ? std::string(m_level->m_levelName) : "Unknown Level";
    auto nameLabel = CCLabelBMFont::create(lvlName.c_str(), "bigFont.fnt");
    nameLabel->limitLabelWidth(leftW - 44.f, 0.55f, 0.25f);
    nameLabel->setPosition({leftW * 0.5f + 6.f, leftH - 38.f});
    m_leftContent->addChild(nameLabel);

    const bool hasValid = optResult.has_value() && optResult->dan.isValid;

    std::string spriteFile = hasValid
        ? fmt::format("{}"_spr, optResult->dan.badgeFilename)
        : std::string("01_1_mm.png"_spr);

    auto badgeSprite = CCSprite::create(spriteFile.c_str());
    if (!badgeSprite || !badgeSprite->getTexture() || badgeSprite->getContentWidth() <= 4.f) {
        badgeSprite = CCSprite::create("dan_icon.png"_spr);
    }
    if (badgeSprite) {
        const float targetW = 78.f;
        const float sc = targetW / std::max(1.f, badgeSprite->getContentWidth());
        badgeSprite->setScale(sc);
        badgeSprite->setPosition({56.f, leftH - 108.f});
        if (!hasValid) {
            badgeSprite->setOpacity(120);
        }
        m_leftContent->addChild(badgeSprite);
    }

    std::string tierText = hasValid ? optResult->dan.displayLabel : (m_isAnalyzing ? "Analyzing..." : "Unrated");
    std::string danNumText = hasValid ? fmt::format("{:.2f}", optResult->dan.danScore) : "--.--";

    auto tierLbl = CCLabelBMFont::create(tierText.c_str(), "goldFont.fnt");
    tierLbl->limitLabelWidth(92.f, 0.44f, 0.22f);
    tierLbl->setPosition({56.f, leftH - 146.f});
    m_leftContent->addChild(tierLbl);

    auto danNumLbl = CCLabelBMFont::create(danNumText.c_str(), "bigFont.fnt");
    danNumLbl->setScale(0.42f);
    danNumLbl->setPosition({56.f, leftH - 162.f});
    m_leftContent->addChild(danNumLbl);

    std::string odValText = hasValid ? fmt::format("{:.2f}", optResult->gdodcd.overallDemand) : "--.--";
    auto odValLbl = CCLabelBMFont::create(odValText.c_str(), "bigFont.fnt");
    odValLbl->limitLabelWidth(86.f, 0.68f, 0.30f);
    odValLbl->setPosition({150.f, leftH - 104.f});
    m_leftContent->addChild(odValLbl);

    auto odUnitLbl = CCLabelBMFont::create("OD", "bigFont.fnt");
    odUnitLbl->setScale(0.58f);
    odUnitLbl->setPosition({150.f, leftH - 128.f});
    m_leftContent->addChild(odUnitLbl);

    auto gdodcdWatermark = CCLabelBMFont::create("GDodc'd!", "chatFont.fnt");
    gdodcdWatermark->setScale(0.75f);
    gdodcdWatermark->setColor({185, 195, 215});
    gdodcdWatermark->setPosition({150.f, leftH - 148.f});
    m_leftContent->addChild(gdodcdWatermark);

    if (hasValid) {
        std::string ctx = fmt::format("Length: {}", gdodcd::lengthTagName(optResult->gdodcd.lengthTag));
        auto ctxLbl = CCLabelBMFont::create(ctx.c_str(), "chatFont.fnt");
        ctxLbl->limitLabelWidth(leftW - 24.f, 0.68f, 0.35f);
        ctxLbl->setColor({170, 225, 255});
        ctxLbl->setPosition({leftW * 0.5f, 76.f});
        m_leftContent->addChild(ctxLbl);
    } else if (optResult.has_value() && !optResult->hitboarder.statusMessage.empty()) {
        auto errLbl = CCLabelBMFont::create(optResult->hitboarder.statusMessage.c_str(), "chatFont.fnt");
        errLbl->limitLabelWidth(leftW - 20.f, 0.58f, 0.30f);
        errLbl->setColor({255, 160, 140});
        errLbl->setPosition({leftW * 0.5f, 76.f});
        m_leftContent->addChild(errLbl);
    }

    auto analyzeMenu = CCMenu::create();
    analyzeMenu->setPosition({leftW * 0.5f, 40.f});
    auto btnSpr = ButtonSprite::create(
        m_isAnalyzing ? "Analyzing..." : "Analyze!",
        130,
        true,
        "bigFont.fnt",
        "GJ_button_01.png",
        34.f,
        0.65f
    );
    auto analyzeBtn = CCMenuItemSpriteExtra::create(
        btnSpr,
        this,
        menu_selector(GeoDanPopup::onAnalyzeClicked)
    );
    analyzeBtn->setEnabled(!m_isAnalyzing);
    analyzeMenu->addChild(analyzeBtn);
    m_leftContent->addChild(analyzeMenu, 10);

    // =========================================================================
    // RIGHT PANE
    // =========================================================================
    std::string mainHeader = "Main skillset: --";
    if (hasValid) {
        const auto mainId = optResult->gdodcd.mainSkillset;
        const double mainScore = optResult->gdodcd.skillsetScores[static_cast<size_t>(mainId)].score;
        mainHeader = fmt::format(
            "Main skillset: {} ({:.2f})",
            gdodcd::skillsetName(mainId),
            mainScore
        );
    }
    auto mainSkillLbl = CCLabelBMFont::create(mainHeader.c_str(), "bigFont.fnt");
    mainSkillLbl->setAnchorPoint({0.f, 0.5f});
    mainSkillLbl->limitLabelWidth(rightW - 24.f, 0.44f, 0.24f);
    mainSkillLbl->setPosition({14.f, rightH - 24.f});
    m_rightContent->addChild(mainSkillLbl);

    std::vector<gdodcd::SkillsetBar> orderedSkills;
    orderedSkills.reserve(gdodcd::kSkillsetCount);
    for (size_t i = 0; i < gdodcd::kSkillsetCount; ++i) {
        if (hasValid) {
            orderedSkills.push_back(optResult->gdodcd.skillsetScores[i]);
        } else {
            orderedSkills.push_back(gdodcd::SkillsetBar{static_cast<gdodcd::SkillsetId>(i), 0.0, 0.0});
        }
    }

    std::stable_sort(orderedSkills.begin(), orderedSkills.end(),
        [](const gdodcd::SkillsetBar& a, const gdodcd::SkillsetBar& b) {
            const bool aActive = a.score > 0.1;
            const bool bActive = b.score > 0.1;
            if (aActive != bActive) return aActive > bActive;
            return a.score > b.score;
        });

    const float scrollX = 14.f;
    const float scrollY = 122.f;
    const float scrollW = rightW - 28.f;
    const float scrollH = 112.f;

    auto scrollBg = CCLayerColor::create({15, 18, 28, 120}, scrollW, scrollH);
    scrollBg->setPosition({scrollX, scrollY});
    m_rightContent->addChild(scrollBg, 1);

    auto scroll = ScrollLayer::create({scrollW, scrollH}, true, false);
    scroll->setPosition({scrollX, scrollY});
    m_rightContent->addChild(scroll, 3);
    m_skillScroll = scroll;

    constexpr int kRows = 5;
    const int numCols = static_cast<int>((orderedSkills.size() + kRows - 1) / kRows);
    const float colWidth = 108.f;
    const float totalContentW = std::max(scrollW, static_cast<float>(numCols) * colWidth + 12.f);

    scroll->m_contentLayer->setContentSize({totalContentW, scrollH});

    for (size_t idx = 0; idx < orderedSkills.size(); ++idx) {
        const int col = static_cast<int>(idx / kRows);
        const int row = static_cast<int>(idx % kRows);

        const auto& bar = orderedSkills[idx];
        const bool isFeatured = hasValid && (bar.score > 0.1);

        const float itemX = 6.f + static_cast<float>(col) * colWidth;
        const float itemY = scrollH - 12.f - static_cast<float>(row) * 21.f;

        std::string entryStr = isFeatured
            ? fmt::format("{}: {:.2f}", gdodcd::skillsetName(bar.id), bar.score)
            : fmt::format("{}: --", gdodcd::skillsetName(bar.id));

        auto itemLbl = CCLabelBMFont::create(entryStr.c_str(), "chatFont.fnt");
        itemLbl->setAnchorPoint({0.f, 0.5f});
        itemLbl->limitLabelWidth(colWidth - 8.f, 0.68f, 0.35f);
        itemLbl->setPosition({itemX, itemY});

        if (isFeatured) {
            itemLbl->setColor({255, 255, 255});
        } else {
            itemLbl->setColor({115, 120, 130});
            itemLbl->setOpacity(155);
        }

        scroll->m_contentLayer->addChild(itemLbl);
    }

    const float trackW = scrollW;
    auto scrollTrack = CCLayerColor::create({25, 30, 42, 210}, trackW, 6.f);
    scrollTrack->setPosition({scrollX, scrollY - 10.f});
    m_rightContent->addChild(scrollTrack, 2);

    const float thumbRatio = std::clamp(scrollW / totalContentW, 0.25f, 1.0f);
    const float thumbW = trackW * thumbRatio;
    m_scrollThumb = CCLayerColor::create({120, 205, 255, 235}, thumbW, 6.f);
    m_scrollThumb->setPosition({scrollX, scrollY - 10.f});
    m_rightContent->addChild(m_scrollThumb, 3);

    // =========================================================================
    // BOTTOM RIGHT: "Diff Graph" Line Chart
    // =========================================================================
    const float graphX = 14.f;
    const float graphY = 22.f;
    const float graphW = rightW - 28.f;
    const float graphH = 82.f;

    auto graphBox = CCLayerColor::create({16, 20, 32, 185}, graphW, graphH);
    graphBox->setPosition({graphX, graphY});
    m_rightContent->addChild(graphBox, 1);

    auto graphBorder = CCDrawNode::create();
    CCPoint boxVerts[4] = {
        {graphX, graphY},
        {graphX + graphW, graphY},
        {graphX + graphW, graphY + graphH},
        {graphX, graphY + graphH}
    };
    graphBorder->drawPolygon(
        boxVerts,
        4,
        ccc4f(0.f, 0.f, 0.f, 0.f),
        1.0f,
        ccc4f(1.f, 1.f, 1.f, 0.45f)
    );
    m_rightContent->addChild(graphBorder, 4);

    if (hasValid && optResult->gdodcd.slices.size() >= 2) {
        const auto& slices = optResult->gdodcd.slices;
        double maxDemand = 1.0;
        for (const auto& s : slices) {
            maxDemand = std::max(maxDemand, s.sliceDemand);
        }

        auto curveNode = CCDrawNode::create();
        const size_t n = slices.size();
        for (size_t i = 0; i + 1 < n; ++i) {
            const float x1 = graphX + 4.f + (static_cast<float>(i) / static_cast<float>(n - 1)) * (graphW - 8.f);
            const float y1 = graphY + 6.f + static_cast<float>(slices[i].sliceDemand / maxDemand) * (graphH - 14.f);

            const float x2 = graphX + 4.f + (static_cast<float>(i + 1) / static_cast<float>(n - 1)) * (graphW - 8.f);
            const float y2 = graphY + 6.f + static_cast<float>(slices[i + 1].sliceDemand / maxDemand) * (graphH - 14.f);

            curveNode->drawSegment(
                {x1, y1},
                {x2, y2},
                1.35f,
                ccc4f(0.35f, 0.85f, 1.0f, 0.95f)
            );
        }
        m_rightContent->addChild(curveNode, 3);
    } else {
        auto emptyGraphLbl = CCLabelBMFont::create("Click Analyze! to generate graph", "chatFont.fnt");
        emptyGraphLbl->setScale(0.62f);
        emptyGraphLbl->setColor({150, 160, 180});
        emptyGraphLbl->setPosition({graphX + graphW * 0.5f, graphY + graphH * 0.5f});
        m_rightContent->addChild(emptyGraphLbl, 3);
    }

    auto diffGraphCaption = CCLabelBMFont::create("Diff Graph", "chatFont.fnt");
    diffGraphCaption->setScale(0.68f);
    diffGraphCaption->setPosition({graphX + graphW * 0.5f, 12.f});
    m_rightContent->addChild(diffGraphCaption, 4);
}

void GeoDanPopup::onAnalyzeClicked(CCObject*) {
    if (!m_level || m_isAnalyzing) return;

    std::string rawLevel = extractDecompressedLevelString(m_level);
    if (rawLevel.empty()) {
        FLAlertLayer::create(
            "GeoDan",
            "Level data is not downloaded yet. Wait for the level to finish loading and try again.",
            "OK"
        )->show();
        return;
    }

    m_isAnalyzing = true;
    this->rebuildContent(std::nullopt);

    const int64_t lvlId = static_cast<int64_t>(m_level->m_levelID);
    const std::string lvlName = m_level->m_levelName;
    WeakRef<GeoDanPopup> selfRef = this;

    GeoDanEngine::get().analyzeAsync(
        std::move(rawLevel),
        lvlId,
        lvlName,
        [selfRef](LevelAnalysisResult result) {
            Loader::get()->queueInMainThread([selfRef, res = std::move(result)]() mutable {
                if (auto self = selfRef.lock()) {
                    self->m_isAnalyzing = false;
                    self->rebuildContent(res);
                }
            });
        },
        AnalysisRequestOptions{.forceRecompute = true}
    );
}

void GeoDanPopup::onInfoClicked(CCObject*) {
    FLAlertLayer::create(
        "About GeoDan & GDodc'd",
        "<cy>GeoDan</c> simulates levels at <cg>240 TPS</c> (Hitboarder + Memory) to assign an osu!mania-inspired <co>Dan Tier</c> (1st Dan to Kappa).\n"
        "<cb>GDodc'd!</c> calculates uncapped <cj>Overall Difficulty (OD)</c> and individual skillset ratings. Drag the skillset bar left/right to inspect all 17 skillsets!",
        "OK"
    )->show();
}

} // namespace geodan::ui
