#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace geode::prelude;

struct ShortcutData {
	std::vector<int> ids;
	std::vector<std::string> names;
	std::vector<std::string> creators;
};

static ShortcutData loadShortcuts() {
	ShortcutData data;
	data.ids = Mod::get()->getSavedValue<std::vector<int>>("shortcut-ids", {});
	data.names = Mod::get()->getSavedValue<std::vector<std::string>>("shortcut-names", {});
	data.creators = Mod::get()->getSavedValue<std::vector<std::string>>("shortcut-creators", {});

	size_t count = std::min(data.ids.size(), data.names.size());
	data.ids.resize(count);
	data.names.resize(count);
	data.creators.resize(count, "");
	return data;
}

static void saveShortcuts(const ShortcutData& data) {
	Mod::get()->setSavedValue("shortcut-ids", data.ids);
	Mod::get()->setSavedValue("shortcut-names", data.names);
	Mod::get()->setSavedValue("shortcut-creators", data.creators);
	(void)Mod::get()->saveData();
}

static bool hasShortcut(int levelID) {
	auto data = loadShortcuts();
	return std::find(data.ids.begin(), data.ids.end(), levelID) != data.ids.end();
}

static CCSprite* createCustomIconSprite(float targetSize) {
	auto spr = CCSprite::create("shortcut-icon.png"_spr);
	if (!spr) {
		spr = CCSprite::createWithSpriteFrameName("GJ_starBtn_001.png");
	}
	if (spr && spr->getContentSize().width > 0.f) {
		float maxSide = std::max(spr->getContentSize().width, spr->getContentSize().height);
		spr->setScale(targetSize / maxSide);
	}
	return spr;
}

static void openLevelByID(int levelID) {
	auto glm = GameLevelManager::sharedState();
	if (auto savedLevel = glm->getSavedLevel(levelID)) {
		auto scene = LevelInfoLayer::scene(savedLevel, false);
		CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.4f, scene));
	} else {
		auto searchObj = GJSearchObject::create(SearchType::Search, std::to_string(levelID));
		auto scene = LevelBrowserLayer::scene(searchObj);
		CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.4f, scene));
	}
}

class ShortcutsPopup : public geode::Popup {
protected:
	ScrollLayer* m_scrollLayer = nullptr;
	Scrollbar* m_scrollbar = nullptr;
	CCNode* m_emptyState = nullptr;
	CCLabelBMFont* m_countLabel = nullptr;
	CCMenuItemSpriteExtra* m_clearBtn = nullptr;

	bool init() {
		if (!Popup::init(380.f, 265.f)) {
			return false;
		}
		this->setTitle("Level Shortcuts");

		CCSize listSize = { m_size.width - 54.f, m_size.height - 86.f };
		CCPoint listCenter = { m_size.width / 2.f - 5.f, m_size.height / 2.f - 2.f };

		// Clean recessed container for the scrollable level list
		auto listBg = CCScale9Sprite::create("square02b_001.png");
		listBg->setColor({ 0, 0, 0 });
		listBg->setOpacity(75);
		listBg->setContentSize({ listSize.width + 8.f, listSize.height + 8.f });
		listBg->setPosition(listCenter);
		m_mainLayer->addChild(listBg);

		m_scrollLayer = ScrollLayer::create(listSize);
		m_scrollLayer->ignoreAnchorPointForPosition(false);
		m_scrollLayer->setAnchorPoint({ 0.5f, 0.5f });
		m_scrollLayer->setPosition(listCenter);
		m_scrollLayer->m_contentLayer->setLayout(
			ColumnLayout::create()
				->setAxisReverse(true)
				->setAxisAlignment(AxisAlignment::End)
				->setAutoGrowAxis(listSize.height)
				->setGap(4.f)
		);
		m_mainLayer->addChild(m_scrollLayer);

		m_scrollbar = Scrollbar::create(m_scrollLayer);
		m_scrollbar->setPosition({
			listCenter.x + listSize.width / 2.f + 12.f,
			listCenter.y
		});
		m_mainLayer->addChild(m_scrollbar);

		// Empty state placeholder
		m_emptyState = CCNode::create();
		m_emptyState->setPosition(listCenter);
		m_emptyState->setVisible(false);
		m_mainLayer->addChild(m_emptyState);

		auto emptyIcon = createCustomIconSprite(34.f);
		emptyIcon->setOpacity(110);
		emptyIcon->setPosition({ 0.f, 24.f });
		m_emptyState->addChild(emptyIcon);

		auto emptyTitle = CCLabelBMFont::create("No Shortcuts Yet", "goldFont.fnt");
		emptyTitle->setScale(0.55f);
		emptyTitle->setPosition({ 0.f, -8.f });
		m_emptyState->addChild(emptyTitle);

		auto emptyHint = CCLabelBMFont::create(
			"Open any online level and tap the shortcut button to pin it here.",
			"chatFont.fnt"
		);
		emptyHint->setScale(0.72f);
		emptyHint->setColor({ 200, 200, 200 });
		emptyHint->setPosition({ 0.f, -26.f });
		m_emptyState->addChild(emptyHint);

		// Footer: saved count on the left, Clear All button on the right
		m_countLabel = CCLabelBMFont::create("", "chatFont.fnt");
		m_countLabel->setScale(0.75f);
		m_countLabel->setColor({ 220, 220, 220 });
		m_countLabel->setAnchorPoint({ 0.f, 0.5f });
		m_countLabel->setPosition({ 24.f, 20.f });
		m_mainLayer->addChild(m_countLabel);

		auto footerMenu = CCMenu::create();
		footerMenu->setPosition({ 0.f, 0.f });
		m_mainLayer->addChild(footerMenu);

		auto clearSpr = ButtonSprite::create("Clear All", "goldFont.fnt", "GJ_button_06.png", 0.7f);
		clearSpr->setScale(0.55f);
		m_clearBtn = CCMenuItemExt::createSpriteExtra(
			clearSpr,
			[this](CCMenuItemSpriteExtra*) {
				geode::createQuickPopup(
					"Clear All Shortcuts",
					"Are you sure you want to remove <cr>all</c> saved level shortcuts?",
					"Cancel", "Clear",
					[this](auto, bool confirmed) {
						if (confirmed) {
							saveShortcuts({});
							this->refreshList();
							Notification::create("All shortcuts cleared", NotificationIcon::Info)->show();
						}
					}
				);
			}
		);
		m_clearBtn->setPosition({ m_size.width - 54.f, 20.f });
		footerMenu->addChild(m_clearBtn);

		this->refreshList();
		return true;
	}

	void refreshList() {
		m_scrollLayer->m_contentLayer->removeAllChildren();
		auto data = loadShortcuts();

		size_t count = data.ids.size();
		m_countLabel->setString(
			fmt::format("{} {} saved", count, count == 1 ? "level" : "levels").c_str()
		);
		m_clearBtn->setVisible(count > 0);

		if (count == 0) {
			m_emptyState->setVisible(true);
			m_scrollLayer->m_contentLayer->setContentSize(m_scrollLayer->getContentSize());
			m_scrollLayer->moveToTop();
			return;
		}

		m_emptyState->setVisible(false);

		float rowWidth = m_scrollLayer->getContentSize().width - 8.f;
		float rowHeight = 44.f;
		float midY = rowHeight / 2.f;

		for (size_t i = 0; i < count; ++i) {
			int id = data.ids[i];
			std::string name = data.names[i];
			std::string creator = data.creators[i];

			auto row = CCNode::create();
			row->setContentSize({ rowWidth, rowHeight });

			// Subtle card background
			auto rowBg = CCScale9Sprite::create("square02b_001.png");
			rowBg->setColor({ 255, 255, 255 });
			rowBg->setOpacity(i % 2 == 0 ? 28 : 18);
			rowBg->setContentSize({ rowWidth, rowHeight });
			rowBg->setPosition({ rowWidth / 2.f, midY });
			row->addChild(rowBg);

			// Level title
			auto nameLabel = CCLabelBMFont::create(name.c_str(), "bigFont.fnt");
			nameLabel->limitLabelWidth(rowWidth - 102.f, 0.48f, 0.2f);
			nameLabel->setAnchorPoint({ 0.f, 0.5f });
			nameLabel->setPosition({ 10.f, midY + 8.f });
			row->addChild(nameLabel);

			// Creator + ID subtitle
			std::string subText = creator.empty()
				? fmt::format("ID: {}", id)
				: fmt::format("by {}  -  ID: {}", creator, id);
			auto subLabel = CCLabelBMFont::create(subText.c_str(), "goldFont.fnt");
			subLabel->limitLabelWidth(rowWidth - 102.f, 0.34f, 0.18f);
			subLabel->setAnchorPoint({ 0.f, 0.5f });
			subLabel->setPosition({ 10.f, midY - 9.f });
			row->addChild(subLabel);

			// Action buttons
			auto rowMenu = CCMenu::create();
			rowMenu->setContentSize({ rowWidth, rowHeight });
			rowMenu->ignoreAnchorPointForPosition(false);
			rowMenu->setAnchorPoint({ 0.f, 0.f });
			rowMenu->setPosition({ 0.f, 0.f });
			row->addChild(rowMenu);

			auto playSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
			playSpr->setScale(0.36f);
			auto playBtn = CCMenuItemExt::createSpriteExtra(
				playSpr,
				[this, id](CCMenuItemSpriteExtra*) {
					this->onClose(nullptr);
					openLevelByID(id);
				}
			);
			playBtn->setPosition({ rowWidth - 54.f, midY });
			rowMenu->addChild(playBtn);

			auto delSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png");
			delSpr->setScale(0.62f);
			auto delBtn = CCMenuItemExt::createSpriteExtra(
				delSpr,
				[this, id, name](CCMenuItemSpriteExtra*) {
					auto current = loadShortcuts();
					for (size_t j = 0; j < current.ids.size(); ++j) {
						if (current.ids[j] == id) {
							current.ids.erase(current.ids.begin() + j);
							current.names.erase(current.names.begin() + j);
							current.creators.erase(current.creators.begin() + j);
							break;
						}
					}
					saveShortcuts(current);
					this->refreshList();
					Notification::create(
						fmt::format("Removed \"{}\"", name),
						NotificationIcon::Info
					)->show();
				}
			);
			delBtn->setPosition({ rowWidth - 20.f, midY });
			rowMenu->addChild(delBtn);

			m_scrollLayer->m_contentLayer->addChild(row);
		}

		m_scrollLayer->m_contentLayer->updateLayout();
		m_scrollLayer->moveToTop();
	}

public:
	static ShortcutsPopup* create() {
		auto ret = new ShortcutsPopup();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

class $modify(ShortcutLevelInfoLayer, LevelInfoLayer) {
	struct Fields {
		CCMenuItemSpriteExtra* m_shortcutBtn = nullptr;
	};

	CCSprite* createShortcutSprite(bool saved) {
		auto icon = createCustomIconSprite(26.f);
		return CircleButtonSprite::create(
			icon,
			saved ? CircleBaseColor::Cyan : CircleBaseColor::Green,
			CircleBaseSize::Medium
		);
	}

	bool init(GJGameLevel* level, bool challenge) {
		if (!LevelInfoLayer::init(level, challenge)) {
			return false;
		}

		bool saved = level && hasShortcut(level->m_levelID.value());

		auto btn = CCMenuItemSpriteExtra::create(
			this->createShortcutSprite(saved),
			this,
			menu_selector(ShortcutLevelInfoLayer::onToggleShortcut)
		);
		btn->setID("level-shortcut-btn"_spr);
		m_fields->m_shortcutBtn = btn;

		if (auto menu = this->getChildByID("left-side-menu")) {
			menu->addChild(btn);
			menu->updateLayout();
		}

		return true;
	}

	void onToggleShortcut(CCObject*) {
		if (!m_level) return;

		int levelID = m_level->m_levelID.value();
		if (levelID <= 0) {
			Notification::create("Only online levels can be pinned", NotificationIcon::Error)->show();
			return;
		}

		std::string levelName(m_level->m_levelName);
		std::string creatorName(m_level->m_creatorName);

		auto data = loadShortcuts();
		auto it = std::find(data.ids.begin(), data.ids.end(), levelID);

		if (it != data.ids.end()) {
			size_t idx = std::distance(data.ids.begin(), it);
			data.ids.erase(data.ids.begin() + idx);
			data.names.erase(data.names.begin() + idx);
			data.creators.erase(data.creators.begin() + idx);
			saveShortcuts(data);

			if (m_fields->m_shortcutBtn) {
				m_fields->m_shortcutBtn->setNormalImage(this->createShortcutSprite(false));
			}
			Notification::create(
				fmt::format("Removed \"{}\" from Level Shortcuts", levelName),
				NotificationIcon::Info
			)->show();
		} else {
			data.ids.push_back(levelID);
			data.names.push_back(levelName);
			data.creators.push_back(creatorName);
			saveShortcuts(data);

			if (m_fields->m_shortcutBtn) {
				m_fields->m_shortcutBtn->setNormalImage(this->createShortcutSprite(true));
			}
			Notification::create(
				fmt::format("Pinned \"{}\" to Level Shortcuts", levelName),
				NotificationIcon::Success
			)->show();
		}
	}
};

class $modify(ShortcutMenuLayer, MenuLayer) {
	bool init() {
		if (!MenuLayer::init()) {
			return false;
		}

		auto icon = createCustomIconSprite(30.f);
		auto spr = CircleButtonSprite::create(
			icon,
			CircleBaseColor::Green,
			CircleBaseSize::MediumAlt
		);

		auto btn = CCMenuItemSpriteExtra::create(
			spr,
			this,
			menu_selector(ShortcutMenuLayer::onOpenShortcutsPopup)
		);
		btn->setID("open-level-shortcuts-btn"_spr);

		if (auto menu = this->getChildByID("bottom-menu")) {
			menu->addChild(btn);
			menu->updateLayout();
		}

		return true;
	}

	void onOpenShortcutsPopup(CCObject*) {
		ShortcutsPopup::create()->show();
	}
};
