#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/CCMouseDispatcher.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <algorithm>
#include <cmath>
#include <chrono>

using namespace geode::prelude;

namespace {
    bool s_isPaused = false;
    bool s_uiHidden = false;

    float s_currentZoom = 1.0f;
    float s_targetZoom = 1.0f;

    CCPoint s_currentPan = CCPointZero;
    CCPoint s_targetPan = CCPointZero;

    PauseLayer* s_pauseLayer = nullptr;
    auto s_lastFrameTime = std::chrono::steady_clock::now();

    CCPoint clampPan(CCPoint pan, float zoom) {
        if (zoom <= 1.0005f) return CCPointZero;
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        float maxX = (winSize.width * (zoom - 1.0f)) * 0.5f;
        float maxY = (winSize.height * (zoom - 1.0f)) * 0.5f;
        return {
            std::clamp(pan.x, -maxX, maxX),
            std::clamp(pan.y, -maxY, maxY)
        };
    }

    void setPauseUIVisible(bool visible) {
        s_uiHidden = !visible;
        if (!s_pauseLayer) return;
        for (auto* child : CCArrayExt<CCNode*>(s_pauseLayer->getChildren())) {
            child->setVisible(visible);
        }
        s_pauseLayer->setOpacity(visible ? 75 : 0);
    }

    void resetView(PlayLayer* pl) {
        s_currentZoom = 1.0f;
        s_targetZoom = 1.0f;
        s_currentPan = CCPointZero;
        s_targetPan = CCPointZero;
        s_uiHidden = false;
        if (pl) {
            pl->setScale(1.0f);
            pl->setAnchorPoint(CCPointZero);
            pl->ignoreAnchorPointForPosition(true);
            pl->setPosition(CCPointZero);
        }
    }

    void applyTransform(PlayLayer* pl) {
        if (!pl) return;
        if (s_currentZoom <= 1.0005f && s_targetZoom <= 1.0005f) {
            s_currentZoom = 1.0f;
            s_targetZoom = 1.0f;
            s_currentPan = CCPointZero;
            s_targetPan = CCPointZero;
            pl->setScale(1.0f);
            pl->setAnchorPoint(CCPointZero);
            pl->ignoreAnchorPointForPosition(true);
            pl->setPosition(CCPointZero);
            return;
        }
        s_currentPan = clampPan(s_currentPan, s_currentZoom);
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        pl->setAnchorPoint({0.5f, 0.5f});
        pl->ignoreAnchorPointForPosition(false);
        pl->setScale(s_currentZoom);
        pl->setPosition(ccpAdd(winSize / 2.f, s_currentPan));
    }
}

class $modify(ZoomDirector, CCDirector) {
    void drawScene() {
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - s_lastFrameTime).count();
        s_lastFrameTime = now;

        if (s_isPaused) {
            if (auto* pl = PlayLayer::get()) {
                float clampedDt = std::clamp(dt, 0.0001f, 0.05f);
                float t = 1.0f - std::exp(-22.0f * clampedDt);

                s_targetPan = clampPan(s_targetPan, s_targetZoom);
                s_currentZoom += (s_targetZoom - s_currentZoom) * t;
                s_currentPan.x += (s_targetPan.x - s_currentPan.x) * t;
                s_currentPan.y += (s_targetPan.y - s_currentPan.y) * t;

                if (std::abs(s_targetZoom - s_currentZoom) < 0.0002f) {
                    s_currentZoom = s_targetZoom;
                }
                if (std::abs(s_targetPan.x - s_currentPan.x) < 0.02f &&
                    std::abs(s_targetPan.y - s_currentPan.y) < 0.02f) {
                    s_currentPan = s_targetPan;
                }

                applyTransform(pl);
            }
        }

        CCDirector::drawScene();
    }
};

class $modify(ZoomPauseLayer, PauseLayer) {
    struct Fields {
        bool m_dragging = false;
        CCPoint m_lastPos = CCPointZero;
    };

    void customSetup() {
        PauseLayer::customSetup();
        s_pauseLayer = this;
        s_isPaused = true;
        s_uiHidden = false;
        s_currentZoom = 1.0f;
        s_targetZoom = 1.0f;
        s_currentPan = CCPointZero;
        s_targetPan = CCPointZero;
        s_lastFrameTime = std::chrono::steady_clock::now();

        this->setTouchEnabled(true);
        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchPriority(10);

        this->addEventListener(
            KeybindSettingPressedEventV3(Mod::get(), "toggle-pause-ui"),
            [this](Keybind const& keybind, bool down, bool repeat, double timestamp) {
                if (!down || repeat || !s_isPaused) return ListenerResult::Propagate;
                setPauseUIVisible(s_uiHidden);
                return ListenerResult::Stop;
            }
        );
    }

    void onExit() {
        if (s_pauseLayer == this) {
            s_pauseLayer = nullptr;
        }
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onExit();
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent* event) {
        if (!s_isPaused || !PlayLayer::get()) return false;
        m_fields->m_dragging = true;
        m_fields->m_lastPos = touch->getLocation();
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent* event) {
        if (!s_isPaused || !m_fields->m_dragging || !PlayLayer::get()) return;
        if (s_targetZoom <= 1.001f) return;
        CCPoint current = touch->getLocation();
        s_targetPan = clampPan(
            ccpAdd(s_targetPan, ccpSub(current, m_fields->m_lastPos)),
            s_targetZoom
        );
        m_fields->m_lastPos = current;
    }

    void ccTouchEnded(CCTouch* touch, CCEvent* event) {
        m_fields->m_dragging = false;
    }

    void ccTouchCancelled(CCTouch* touch, CCEvent* event) {
        m_fields->m_dragging = false;
    }

    void onResume(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onResume(sender);
    }

    void onRestart(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onRestart(sender);
    }

    void onRestartFull(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onRestartFull(sender);
    }

    void onQuit(CCObject* sender) {
        s_isPaused = false;
        resetView(PlayLayer::get());
        PauseLayer::onQuit(sender);
    }
};

class $modify(ZoomMouseDispatcher, CCMouseDispatcher) {
    bool dispatchScrollMSG(float y, float x) {
        if (s_isPaused && PlayLayer::get()) {
            float speed = static_cast<float>(Mod::get()->getSettingValue<double>("zoom-speed"));
            float factor = (y < 0) ? (1.0f + speed) : (1.0f / (1.0f + speed));
            float prevTarget = s_targetZoom;
            float nextTarget = std::clamp(prevTarget * factor, 1.0f, 25.0f);

            if (nextTarget <= 1.001f) {
                s_targetZoom = 1.0f;
                s_targetPan = CCPointZero;
                if (s_uiHidden) {
                    setPauseUIVisible(true);
                }
            } else {
                auto winSize = CCDirector::sharedDirector()->getWinSize();
                CCPoint center = winSize / 2.f;
                CCPoint mouseRel = ccpSub(getMousePos(), center);
                float ratio = nextTarget / prevTarget;

                s_targetPan = clampPan(
                    ccpSub(mouseRel, ccpMult(ccpSub(mouseRel, s_targetPan), ratio)),
                    nextTarget
                );
                s_targetZoom = nextTarget;

                if (!s_uiHidden) {
                    setPauseUIVisible(false);
                }
            }

            return true;
        }
        return CCMouseDispatcher::dispatchScrollMSG(y, x);
    }
};
