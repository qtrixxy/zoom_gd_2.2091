#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/CCMouseDispatcher.hpp>
#include <algorithm>

using namespace geode::prelude;

namespace {
    bool s_isPaused = false;
    bool s_uiHidden = false;
    float s_zoom = 1.0f;
    CCPoint s_panOffset = CCPointZero;
    PauseLayer* s_pauseLayer = nullptr;

    void setPauseUIVisible(bool visible) {
        s_uiHidden = !visible;
        if (!s_pauseLayer) return;
        for (auto* child : CCArrayExt<CCNode*>(s_pauseLayer->getChildren())) {
            child->setVisible(visible);
        }
        s_pauseLayer->setOpacity(visible ? 75 : 0);
    }

    void resetView(PlayLayer* pl) {
        s_zoom = 1.0f;
        s_panOffset = CCPointZero;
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
        if (s_zoom <= 1.001f) {
            s_zoom = 1.0f;
            s_panOffset = CCPointZero;
            pl->setScale(1.0f);
            pl->setAnchorPoint(CCPointZero);
            pl->ignoreAnchorPointForPosition(true);
            pl->setPosition(CCPointZero);
            return;
        }
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        pl->setAnchorPoint({0.5f, 0.5f});
        pl->ignoreAnchorPointForPosition(false);
        pl->setScale(s_zoom);
        pl->setPosition(ccpAdd(winSize / 2.f, s_panOffset));
    }
}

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
        s_zoom = 1.0f;
        s_panOffset = CCPointZero;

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
        if (s_zoom <= 1.001f) return;
        CCPoint current = touch->getLocation();
        s_panOffset = ccpAdd(s_panOffset, ccpSub(current, m_fields->m_lastPos));
        m_fields->m_lastPos = current;
        applyTransform(PlayLayer::get());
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
            s_zoom = std::clamp(s_zoom * factor, 1.0f, 25.0f);

            if (s_zoom > 1.001f && !s_uiHidden) {
                setPauseUIVisible(false);
            } else if (s_zoom <= 1.001f && s_uiHidden) {
                setPauseUIVisible(true);
            }

            applyTransform(PlayLayer::get());
            return true;
        }
        return CCMouseDispatcher::dispatchScrollMSG(y, x);
    }
};
