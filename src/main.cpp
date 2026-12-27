#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

struct Broken {
    GameObject* obj;
    bool disabled, disabled2, groupDisabled;
};

class $modify(SwordLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* sword = nullptr;
        double attackUntil = 0.0;
        bool secondPlayer = false;
        std::vector<Broken> broken;
    };

    static void box(CCDrawNode* n, float x1, float y1, float x2, float y2, ccColor4F c) {
        CCPoint p[4] = { ccp(x1, y1), ccp(x2, y1), ccp(x2, y2), ccp(x1, y2) };
        n->drawPolygon(p, 4, c, 0.f, c);
    }

    void attack(bool isPlayer1) {
        m_fields->secondPlayer = !isPlayer1;
        m_fields->attackUntil = m_gameState.m_levelTime + 0.15;
    }

    void breakInRange() {
        auto player = m_fields->secondPlayer ? m_player2 : m_player1;
        if (!player || !m_objects) return;
        float dir = player->m_isGoingLeft ? -1.f : 1.f;
        auto pos = player->getPosition();
        // 2 blocks forward (1 block = 30 units)
        CCRect reach(dir > 0 ? pos.x : pos.x - 75.f, pos.y - 12.f, 75.f, 24.f);

        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj || obj->m_isDisabled) continue;
            auto t = obj->m_objectType;
            bool target = t == GameObjectType::Solid || t == GameObjectType::Slope ||
                t == GameObjectType::Hazard || t == GameObjectType::AnimatedHazard ||
                t == GameObjectType::Breakable;
            if (!target || !reach.intersectsRect(obj->getObjectRect())) continue;

            m_fields->broken.push_back({ obj, obj->m_isDisabled, obj->m_isDisabled2, obj->m_isGroupDisabled });
            obj->m_isDisabled = true;
            obj->m_isDisabled2 = true;
            obj->m_isGroupDisabled = true;
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_player1 || !m_player1->getParent()) return;

        auto& sword = m_fields->sword;
        if (!sword) {
            sword = CCDrawNode::create();
            ccColor4F copper = { 0.80f, 0.45f, 0.22f, 1.f };
            ccColor4F light = { 0.95f, 0.65f, 0.40f, 1.f };
            ccColor4F dark = { 0.45f, 0.22f, 0.10f, 1.f };
            box(sword, 0, -2, 6, 2, dark);     // handle
            box(sword, 6, -7, 9, 7, copper);   // guard
            box(sword, 9, -3, 24, 3, copper);  // blade
            box(sword, 9, 0, 24, 3, light);    // shine
            box(sword, 24, -2, 28, 2, light);  // tip
            m_player1->getParent()->addChild(sword, 1000);
        }

        bool attacking = m_gameState.m_levelTime < m_fields->attackUntil;
        if (attacking) this->breakInRange();

        float dir = m_player1->m_isGoingLeft ? -1.f : 1.f;
        float thrust = attacking ? 24.f : 8.f;
        sword->setPosition(m_player1->getPosition() + ccp(dir * thrust, -2.f));
        sword->setScaleX(dir);

        for (auto& b : m_fields->broken) b.obj->setOpacity(0);
    }

    void resetLevel() {
        for (auto& b : m_fields->broken) {
            b.obj->m_isDisabled = b.disabled;
            b.obj->m_isDisabled2 = b.disabled2;
            b.obj->m_isGroupDisabled = b.groupDisabled;
            b.obj->setOpacity(255);
        }
        m_fields->broken.clear();
        m_fields->attackUntil = 0.0;
        PlayLayer::resetLevel();
    }
};

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!down || button != 1) return;
        if (auto layer = typeinfo_cast<PlayLayer*>(this)) {
            static_cast<SwordLayer*>(layer)->attack(isPlayer1);
        }
    }
};
