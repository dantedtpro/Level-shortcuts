#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <cctype>
#include <numeric>
#include <string>
#include <vector>

using namespace geode::prelude;

enum class Category : int {
	None = 0,
	Grinding = 1,
	Favorites = 2
};

enum class TabFilter : int {
	All = 0,
	Grinding = 1,
	Favorites = 2
};

enum class SortMode : int {
	Manual = 0,
	Difficulty = 1,
	Name = 2
};

struct ShortcutData {
	std::vector<int> ids;
	std::vector<std::string> names;
	std::vector<std::string> creators;
	std::vector<int> difficulties;
	std::vector<int> featureStates;
	std::vector<int> categories;
	std::vector<int> percents;
};

static std::string toLowerCopy(std::string s) {
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return s;
}

static int getLevelDifficultyInt(GJGameLevel* level) {
	if (!level) return 0;
	if (level->m_autoLevel) return -1;
	if (level->m_demon.value() > 0) {
		switch (level->m_demonDifficulty) {
			case 3: return 7;  // Easy Demon
			case 4: return 8;  // Medium Demon
			case 5: return 9;  // Insane Demon
			case 6: return 10; // Extreme Demon
			default: return 6; // Hard Demon
		}
	}
	return level->getAverageDifficulty();
}

static int difficultySortRank(int diff) {
	if (diff == 0) return -1;  // N/A at bottom
	if (diff == -1) return 0;  // Auto
	return diff;               // 1 (Easy) .. 10 (Extreme Demon)
}

static int getLevelFeatureStateInt(GJGameLevel* level) {
	if (!level) return 0;
	if (level->m_isEpic == 3) return 4; // Mythic
	if (level->m_isEpic == 2) return 3; // Legendary
	if (level->m_isEpic == 1) return 2; // Epic
	if (level->m_featured > 0) return 1; // Featured
	return 0;
}

static GJFeatureState toFeatureState(int state) {
	switch (state) {
		case 1: return GJFeatureState::Featured;
		case 2: return GJFeatureState::Epic;
		case 3: return GJFeatureState::Legendary;
		case 4: return GJFeatureState::Mythic;
		default: return GJFeatureState::None;
	}
}

static char const* getPopupThemeBg() {
	auto theme = Mod::get()->getSettingValue<std::string>("popup-theme");
	if (theme == "Blue") return "GJ_square02.png";
	if (theme == "Green") return "GJ_square03.png";
	if (theme == "Purple") return "GJ_square04.png";
	if (theme == "Dark") return "GJ_square05.png";
	return "GJ_square01.png";
}

static ShortcutData loadShortcuts() {
	ShortcutData data;
	data.ids = Mod::get()->getSavedValue<std::vector<int>>("shortcut-ids", {});
	data.names = Mod::get()->getSavedValue<std::vector<std::string>>("shortcut-names", {});
	data.creators = Mod::get()->getSavedValue<std::vector<std::string>>("shortcut-creators", {});
	data.difficulties = Mod::get()->getSavedValue<std::vector<int>>("shortcut-difficulties", {});
	data.featureStates = Mod::get()->getSavedValue<std::vector<int>>("shortcut-features", {});
	data.categories = Mod::get()->getSavedValue<std::vector<int>>("shortcut-categories", {});
	data.percents = Mod::get()->getSavedValue<std::vector<int>>("shortcut-percents", {});

	size_t count = std::min(data.ids.size(), data.names.size());
	data.ids.resize(count);
	data.names.resize(count);
	data.creators.resize(count, "");
	data.difficulties.resize(count, 0);
	data.featureStates.resize(count, 0);
	data.categories.resize(count, 0);
	data.percents.resize(count, 0);
	return data;
}

static void saveShortcuts(const ShortcutData& data) {
	Mod::get()->setSavedValue("shortcut-ids", data.ids);
	Mod::get()->setSavedValue("shortcut-names", data.names);
	Mod::get()->setSavedValue("shortcut-creators", data.creators);
	Mod::get()->setSavedValue("shortcut-difficulties", data.difficulties);
	Mod::get()->setSavedValue("shortcut-features", data.featureStates);
	Mod::get()->setSavedValue("shortcut-categories", data.categories);
	Mod::get()->setSavedValue("shortcut-percents", data.percents);
	(void)Mod::get()->saveData();
}

static void swapShortcutEntries(ShortcutData& data, size_t a, size_t b) {
	std::swap(data.ids[a], data.ids[b]);
	std::swap(data.names[a], data.names[b]);
	std::swap(data.creators[a], data.creators[b]);
	std::swap(data.difficulties[a], data.difficulties[b]);
	std::swap(data.featureStates[a], data.featureStates[b]);
	std::swap(data.categories[a], data.categories[b]);
	std::swap(data.percents[a], data.percents[b]);
}

static void eraseShortcutEntry(ShortcutData& data, size_t idx) {
	data.ids.erase(data.ids.begin() + idx);
	data.names.erase(data.names.begin() + idx);
	data.creators.erase(data.creators.begin() + idx);
	data.difficulties.erase(data.difficulties.begin() + idx);
	data.featureStates.erase(data.featureStates.begin() + idx);
	data.categories.erase(data.categories.begin() + idx);
	data.percents.erase(data.percents.begin() + idx);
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

static CCNode* createPillSprite(
	std::string const& text,
	CCSize size,
	ccColor3B bgColor,
	GLubyte bgOpacity,
	ccColor3B textColor,
	float fontScale
) {
	auto node = CCNode::create();
	node->setContentSize(size);

	auto bg = CCScale9Sprite::create("square02b_001.png");
	bg->setColor(bgColor);
	bg->setOpacity(bgOpacity);
	bg->setContentSize(size);
	bg->setPosition(size / 2.f);
	node->addChild(bg);

	auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
	label->setColor(textColor);
	label->limitLabelWidth(size.width - 8.f, fontScale, 0.16f);
	label->setPosition({ size.width / 2.f, size.height / 2.f + 0.5f });
	node->addChild(label);

	return node;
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
	CCLabelBMFont* m_emptyTitle = nullptr;
	CCLabelBMFont* m_emptyHint = nullptr;
	CCLabelBMFont* m_countLabel = nullptr;
	CCMenuItemSpriteExtra* m_clearBtn = nullptr;
	CCMenu* m_toolbarMenu = nullptr;
	CCMenuItemSpriteExtra* m_tabAllBtn = nullptr;
	CCMenuItemSpriteExtra* m_tabGrindBtn = nullptr;
	CCMenuItemSpriteExtra* m_tabFavBtn = nullptr;
	CCMenuItemSpriteExtra* m_sortBtn = nullptr;
	TextInput* m_searchInput = nullptr;

	TabFilter m_activeTab = TabFilter::All;
	SortMode m_sortMode = SortMode::Manual;
	std::string m_searchQuery;

	CCNode* makeTabVisual(std::string const& label, float width, bool active) {
		return createPillSprite(
			label,
			{ width, 21.f },
			active ? ccColor3B{ 55, 165, 255 } : ccColor3B{ 0, 0, 0 },
			active ? 210 : 95,
			active ? ccColor3B{ 255, 255, 255 } : ccColor3B{ 195, 195, 195 },
			0.32f
		);
	}

	CCNode* makeSortVisual() {
		std::string label = "Manual";
		ccColor3B bg = { 0, 0, 0 };
		GLubyte op = 105;
		if (m_sortMode == SortMode::Difficulty) {
			label = "Diff";
			bg = { 215, 115, 35 };
			op = 200;
		} else if (m_sortMode == SortMode::Name) {
			label = "A - Z";
			bg = { 65, 175, 95 };
			op = 200;
		}
		return createPillSprite(label, { 58.f, 21.f }, bg, op, { 255, 255, 255 }, 0.30f);
	}

	void updateToolbarVisuals() {
		if (m_tabAllBtn) {
			m_tabAllBtn->setNormalImage(this->makeTabVisual("All", 40.f, m_activeTab == TabFilter::All));
		}
		if (m_tabGrindBtn) {
			m_tabGrindBtn->setNormalImage(this->makeTabVisual("Grinding", 66.f, m_activeTab == TabFilter::Grinding));
		}
		if (m_tabFavBtn) {
			m_tabFavBtn->setNormalImage(this->makeTabVisual("Favorites", 68.f, m_activeTab == TabFilter::Favorites));
		}
		if (m_sortBtn) {
			m_sortBtn->setNormalImage(this->makeSortVisual());
		}
	}

	bool init() {
		if (!Popup::init(430.f, 290.f, getPopupThemeBg())) {
			return false;
		}

		this->setTitle("Level Shortcuts");

		// Top toolbar: category tabs (left), search bar (center-right), sort button (right)
		float toolbarY = m_size.height - 54.f;

		m_toolbarMenu = CCMenu::create();
		m_toolbarMenu->setPosition({ 0.f, 0.f });
		m_mainLayer->addChild(m_toolbarMenu);

		m_tabAllBtn = CCMenuItemExt::createSpriteExtra(
			this->makeTabVisual("All", 40.f, true),
			[this](CCMenuItemSpriteExtra*) {
				if (m_activeTab != TabFilter::All) {
					m_activeTab = TabFilter::All;
					this->updateToolbarVisuals();
					this->refreshList();
				}
			}
		);
		m_tabAllBtn->setPosition({ 42.f, toolbarY });
		m_toolbarMenu->addChild(m_tabAllBtn);

		m_tabGrindBtn = CCMenuItemExt::createSpriteExtra(
			this->makeTabVisual("Grinding", 66.f, false),
			[this](CCMenuItemSpriteExtra*) {
				if (m_activeTab != TabFilter::Grinding) {
					m_activeTab = TabFilter::Grinding;
					this->updateToolbarVisuals();
					this->refreshList();
				}
			}
		);
		m_tabGrindBtn->setPosition({ 99.f, toolbarY });
		m_toolbarMenu->addChild(m_tabGrindBtn);

		m_tabFavBtn = CCMenuItemExt::createSpriteExtra(
			this->makeTabVisual("Favorites", 68.f, false),
			[this](CCMenuItemSpriteExtra*) {
				if (m_activeTab != TabFilter::Favorites) {
					m_activeTab = TabFilter::Favorites;
					this->updateToolbarVisuals();
					this->refreshList();
				}
			}
		);
		m_tabFavBtn->setPosition({ 170.f, toolbarY });
		m_toolbarMenu->addChild(m_tabFavBtn);

		m_searchInput = TextInput::create(148.f, "Search...", "chatFont.fnt");
		m_searchInput->setScale(0.82f);
		m_searchInput->setPosition({ 274.f, toolbarY });
		m_searchInput->setCallback([this](std::string const& str) {
			m_searchQuery = str;
			this->refreshList();
		});
		m_mainLayer->addChild(m_searchInput);

		m_sortBtn = CCMenuItemExt::createSpriteExtra(
			this->makeSortVisual(),
			[this](CCMenuItemSpriteExtra*) {
				int next = (static_cast<int>(m_sortMode) + 1) % 3;
				m_sortMode = static_cast<SortMode>(next);
				this->updateToolbarVisuals();
				this->refreshList();
			}
		);
		m_sortBtn->setPosition({ 374.f, toolbarY });
		m_toolbarMenu->addChild(m_sortBtn);

		// Recessed container for the scrollable level list
		CCSize listSize = { 370.f, 178.f };
		CCPoint listCenter = { 208.f, 127.f };

		auto listBg = CCScale9Sprite::create("square02b_001.png");
		listBg->setColor({ 0, 0, 0 });
		listBg->setOpacity(85);
		listBg->setContentSize({ listSize.width + 10.f, listSize.height + 10.f });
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
				->setGap(5.f)
		);
		m_mainLayer->addChild(m_scrollLayer);

		m_scrollbar = Scrollbar::create(m_scrollLayer);
		m_scrollbar->setPosition({
			listCenter.x + listSize.width / 2.f + 13.f,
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

		m_emptyTitle = CCLabelBMFont::create("No Shortcuts Yet", "goldFont.fnt");
		m_emptyTitle->setScale(0.56f);
		m_emptyTitle->setPosition({ 0.f, -8.f });
		m_emptyState->addChild(m_emptyTitle);

		m_emptyHint = CCLabelBMFont::create(
			"Open any online level and tap the shortcut button to pin it here.",
			"chatFont.fnt"
		);
		m_emptyHint->setScale(0.72f);
		m_emptyHint->setColor({ 205, 205, 205 });
		m_emptyHint->setPosition({ 0.f, -26.f });
		m_emptyState->addChild(m_emptyHint);

		// Footer: saved count on the left, Clear All button on the right
		m_countLabel = CCLabelBMFont::create("", "chatFont.fnt");
		m_countLabel->setScale(0.75f);
		m_countLabel->setColor({ 220, 220, 220 });
		m_countLabel->setAnchorPoint({ 0.f, 0.5f });
		m_countLabel->setPosition({ 22.f, 18.f });
		m_mainLayer->addChild(m_countLabel);

		auto footerMenu = CCMenu::create();
		footerMenu->setPosition({ 0.f, 0.f });
		m_mainLayer->addChild(footerMenu);

		auto clearSpr = ButtonSprite::create("Clear All", "goldFont.fnt", "GJ_button_06.png", 0.7f);
		clearSpr->setScale(0.52f);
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
		m_clearBtn->setPosition({ m_size.width - 54.f, 18.f });
		footerMenu->addChild(m_clearBtn);

		this->refreshList();
		return true;
	}

	void refreshList() {
		m_scrollLayer->m_contentLayer->removeAllChildren();
		auto data = loadShortcuts();
		auto glm = GameLevelManager::sharedState();

		size_t totalCount = data.ids.size();
		m_clearBtn->setVisible(totalCount > 0);

		// Refresh live cached metadata (difficulty, feature state, normal %)
		for (size_t i = 0; i < totalCount; ++i) {
			if (auto savedLevel = glm->getSavedLevel(data.ids[i])) {
				data.difficulties[i] = getLevelDifficultyInt(savedLevel);
				data.featureStates[i] = getLevelFeatureStateInt(savedLevel);
				data.percents[i] = savedLevel->m_normalPercent.value();
			}
		}

		// Filter by active category tab and search query
		std::string queryLower = toLowerCopy(m_searchQuery);
		std::vector<size_t> visibleIndices;
		visibleIndices.reserve(totalCount);

		for (size_t i = 0; i < totalCount; ++i) {
			if (m_activeTab == TabFilter::Grinding && data.categories[i] != static_cast<int>(Category::Grinding)) {
				continue;
			}
			if (m_activeTab == TabFilter::Favorites && data.categories[i] != static_cast<int>(Category::Favorites)) {
				continue;
			}
			if (!queryLower.empty()) {
				std::string haystack = toLowerCopy(
					fmt::format("{} {} {}", data.names[i], data.creators[i], data.ids[i])
				);
				if (haystack.find(queryLower) == std::string::npos) {
					continue;
				}
			}
			visibleIndices.push_back(i);
		}

		// Apply sorting
		if (m_sortMode == SortMode::Difficulty) {
			std::stable_sort(visibleIndices.begin(), visibleIndices.end(), [&](size_t a, size_t b) {
				int rankA = difficultySortRank(data.difficulties[a]);
				int rankB = difficultySortRank(data.difficulties[b]);
				if (rankA != rankB) return rankA > rankB;
				return toLowerCopy(data.names[a]) < toLowerCopy(data.names[b]);
			});
		} else if (m_sortMode == SortMode::Name) {
			std::stable_sort(visibleIndices.begin(), visibleIndices.end(), [&](size_t a, size_t b) {
				return toLowerCopy(data.names[a]) < toLowerCopy(data.names[b]);
			});
		}

		size_t shownCount = visibleIndices.size();
		if (shownCount == totalCount) {
			m_countLabel->setString(
				fmt::format("{} {} saved", totalCount, totalCount == 1 ? "level" : "levels").c_str()
			);
		} else {
			m_countLabel->setString(
				fmt::format("Showing {} of {} {}", shownCount, totalCount, totalCount == 1 ? "level" : "levels").c_str()
			);
		}

		if (shownCount == 0) {
			if (totalCount == 0) {
				m_emptyTitle->setString("No Shortcuts Yet");
				m_emptyHint->setString("Open any online level and tap the shortcut button to pin it here.");
			} else {
				m_emptyTitle->setString("No Matching Levels");
				m_emptyHint->setString("Try switching tabs or clearing your search filter.");
			}
			m_emptyState->setVisible(true);
			m_scrollLayer->m_contentLayer->setContentSize(m_scrollLayer->getContentSize());
			m_scrollLayer->moveToTop();
			return;
		}

		m_emptyState->setVisible(false);

		bool canReorder = (m_sortMode == SortMode::Manual && queryLower.empty() && shownCount > 1);
		float leftOffset = canReorder ? 22.f : 0.f;
		float rowWidth = m_scrollLayer->getContentSize().width;
		float rowHeight = 54.f;
		float midY = rowHeight / 2.f;

		for (size_t vIdx = 0; vIdx < shownCount; ++vIdx) {
			size_t realIdx = visibleIndices[vIdx];
			int id = data.ids[realIdx];
			std::string name = data.names[realIdx];
			std::string creator = data.creators[realIdx];
			int difficulty = data.difficulties[realIdx];
			int featureState = data.featureStates[realIdx];
			int category = data.categories[realIdx];
			int percent = data.percents[realIdx];

			auto row = CCNode::create();
			row->setContentSize({ rowWidth, rowHeight });

			// Card background with subtle alternating contrast
			auto rowBg = CCScale9Sprite::create("square02b_001.png");
			rowBg->setColor({ 255, 255, 255 });
			rowBg->setOpacity(vIdx % 2 == 0 ? 28 : 16);
			rowBg->setContentSize({ rowWidth, rowHeight });
			rowBg->setPosition({ rowWidth / 2.f, midY });
			row->addChild(rowBg);

			// Row interactive menu
			auto rowMenu = CCMenu::create();
			rowMenu->setContentSize({ rowWidth, rowHeight });
			rowMenu->ignoreAnchorPointForPosition(false);
			rowMenu->setAnchorPoint({ 0.f, 0.f });
			rowMenu->setPosition({ 0.f, 0.f });
			row->addChild(rowMenu);

			// Reorder up/down buttons in Manual mode
			if (canReorder) {
				if (vIdx > 0) {
					size_t prevRealIdx = visibleIndices[vIdx - 1];
					auto upSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
					upSpr->setRotation(90.f);
					upSpr->setScale(0.32f);
					auto upBtn = CCMenuItemExt::createSpriteExtra(
						upSpr,
						[this, realIdx, prevRealIdx](CCMenuItemSpriteExtra*) {
							auto current = loadShortcuts();
							if (realIdx < current.ids.size() && prevRealIdx < current.ids.size()) {
								swapShortcutEntries(current, realIdx, prevRealIdx);
								saveShortcuts(current);
								this->refreshList();
							}
						}
					);
					upBtn->setPosition({ 13.f, midY + 11.f });
					rowMenu->addChild(upBtn);
				}

				if (vIdx + 1 < shownCount) {
					size_t nextRealIdx = visibleIndices[vIdx + 1];
					auto downSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
					downSpr->setRotation(-90.f);
					downSpr->setScale(0.32f);
					auto downBtn = CCMenuItemExt::createSpriteExtra(
						downSpr,
						[this, realIdx, nextRealIdx](CCMenuItemSpriteExtra*) {
							auto current = loadShortcuts();
							if (realIdx < current.ids.size() && nextRealIdx < current.ids.size()) {
								swapShortcutEntries(current, realIdx, nextRealIdx);
								saveShortcuts(current);
								this->refreshList();
							}
						}
					);
					downBtn->setPosition({ 13.f, midY - 11.f });
					rowMenu->addChild(downBtn);
				}
			}

			// Difficulty face
			if (auto diffSpr = GJDifficultySprite::create(difficulty, GJDifficultyName::Short)) {
				diffSpr->updateFeatureState(toFeatureState(featureState));
				bool isDemon = difficulty >= 6;
				float scale = (isDemon || featureState >= 2) ? 0.66f : 0.74f;
				diffSpr->setScale(scale);
				diffSpr->setPosition({ leftOffset + 24.f, midY });
				row->addChild(diffSpr);
			}

			// Vertical divider
			auto divider = CCScale9Sprite::create("square02b_001.png");
			divider->setColor({ 255, 255, 255 });
			divider->setOpacity(30);
			divider->setContentSize({ 1.f, rowHeight - 16.f });
			divider->setPosition({ leftOffset + 47.f, midY });
			row->addChild(divider);

			// Level title & subtitle
			float textStartX = leftOffset + 55.f;
			float maxTextWidth = rowWidth - textStartX - 108.f;

			auto nameLabel = CCLabelBMFont::create(name.c_str(), "bigFont.fnt");
			nameLabel->limitLabelWidth(maxTextWidth, 0.46f, 0.20f);
			nameLabel->setAnchorPoint({ 0.f, 0.5f });
			nameLabel->setPosition({ textStartX, midY + 9.f });
			row->addChild(nameLabel);

			if (!creator.empty()) {
				auto creatorLabel = CCLabelBMFont::create(
					fmt::format("by {}", creator).c_str(),
					"goldFont.fnt"
				);
				creatorLabel->limitLabelWidth(maxTextWidth * 0.60f, 0.36f, 0.18f);
				creatorLabel->setAnchorPoint({ 0.f, 0.5f });
				creatorLabel->setPosition({ textStartX, midY - 9.f });
				row->addChild(creatorLabel);

				float idX = textStartX + creatorLabel->getScaledContentSize().width + 7.f;
				auto idLabel = CCLabelBMFont::create(
					fmt::format("ID: {}", id).c_str(),
					"chatFont.fnt"
				);
				idLabel->setColor({ 185, 185, 185 });
				idLabel->limitLabelWidth(std::max(28.f, (textStartX + maxTextWidth) - idX), 0.65f, 0.38f);
				idLabel->setAnchorPoint({ 0.f, 0.5f });
				idLabel->setPosition({ idX, midY - 10.f });
				row->addChild(idLabel);
			} else {
				auto idLabel = CCLabelBMFont::create(
					fmt::format("ID: {}", id).c_str(),
					"chatFont.fnt"
				);
				idLabel->setColor({ 185, 185, 185 });
				idLabel->setScale(0.70f);
				idLabel->setAnchorPoint({ 0.f, 0.5f });
				idLabel->setPosition({ textStartX, midY - 10.f });
				row->addChild(idLabel);
			}

			// Status column: Normal % on top, Category tag toggle below
			float statusX = rowWidth - 82.f;

			auto pctLabel = CCLabelBMFont::create(
				fmt::format("{}%", percent).c_str(),
				"bigFont.fnt"
			);
			pctLabel->setScale(0.32f);
			if (percent >= 100) {
				pctLabel->setColor({ 255, 215, 70 });
			} else if (percent > 0) {
				pctLabel->setColor({ 115, 255, 130 });
			} else {
				pctLabel->setColor({ 165, 165, 165 });
			}
			pctLabel->setPosition({ statusX, midY + 10.f });
			row->addChild(pctLabel);

			std::string catText = "TAG";
			ccColor3B catBg = { 0, 0, 0 };
			GLubyte catOp = 75;
			ccColor3B catFg = { 165, 165, 165 };
			if (category == static_cast<int>(Category::Grinding)) {
				catText = "GRIND";
				catBg = { 225, 120, 30 };
				catOp = 210;
				catFg = { 255, 255, 255 };
			} else if (category == static_cast<int>(Category::Favorites)) {
				catText = "FAV";
				catBg = { 215, 170, 25 };
				catOp = 215;
				catFg = { 255, 255, 255 };
			}

			auto catSpr = createPillSprite(catText, { 38.f, 15.f }, catBg, catOp, catFg, 0.24f);
			auto catBtn = CCMenuItemExt::createSpriteExtra(
				catSpr,
				[this, id](CCMenuItemSpriteExtra*) {
					auto current = loadShortcuts();
					for (size_t j = 0; j < current.ids.size(); ++j) {
						if (current.ids[j] == id) {
							current.categories[j] = (current.categories[j] + 1) % 3;
							break;
						}
					}
					saveShortcuts(current);
					this->refreshList();
				}
			);
			catBtn->setPosition({ statusX, midY - 9.f });
			rowMenu->addChild(catBtn);

			// Play button
			auto playSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
			playSpr->setScale(0.36f);
			auto playBtn = CCMenuItemExt::createSpriteExtra(
				playSpr,
				[this, id](CCMenuItemSpriteExtra*) {
					this->onClose(nullptr);
					openLevelByID(id);
				}
			);
			playBtn->setPosition({ rowWidth - 44.f, midY });
			rowMenu->addChild(playBtn);

			// Delete button
			auto delSpr = CCSprite::createWithSpriteFrameName("GJ_trashBtn_001.png");
			delSpr->setScale(0.58f);
			auto delBtn = CCMenuItemExt::createSpriteExtra(
				delSpr,
				[this, id, name](CCMenuItemSpriteExtra*) {
					auto current = loadShortcuts();
					for (size_t j = 0; j < current.ids.size(); ++j) {
						if (current.ids[j] == id) {
							eraseShortcutEntry(current, j);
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
			delBtn->setPosition({ rowWidth - 16.f, midY });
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
			eraseShortcutEntry(data, idx);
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
			data.difficulties.push_back(getLevelDifficultyInt(m_level));
			data.featureStates.push_back(getLevelFeatureStateInt(m_level));
			data.categories.push_back(static_cast<int>(Category::None));
			data.percents.push_back(m_level->m_normalPercent.value());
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

		auto loc = Mod::get()->getSettingValue<std::string>("menu-location");
		std::string menuID = "bottom-menu";
		CircleBaseSize btnSize = CircleBaseSize::MediumAlt;
		float iconSize = 30.f;

		if (loc == "Right Side Menu") {
			menuID = "right-side-menu";
			btnSize = CircleBaseSize::Medium;
			iconSize = 26.f;
		} else if (loc == "Top Right Menu") {
			menuID = "top-right-menu";
			btnSize = CircleBaseSize::Small;
			iconSize = 20.f;
		}

		auto menu = this->getChildByID(menuID);
		if (!menu) {
			menu = this->getChildByID("bottom-menu");
			btnSize = CircleBaseSize::MediumAlt;
			iconSize = 30.f;
		}

		auto icon = createCustomIconSprite(iconSize);
		auto spr = CircleButtonSprite::create(
			icon,
			CircleBaseColor::Green,
			btnSize
		);

		auto btn = CCMenuItemSpriteExtra::create(
			spr,
			this,
			menu_selector(ShortcutMenuLayer::onOpenShortcutsPopup)
		);
		btn->setID("open-level-shortcuts-btn"_spr);

		if (menu) {
			menu->addChild(btn);
			menu->updateLayout();
		}

		return true;
	}

	void onOpenShortcutsPopup(CCObject*) {
		ShortcutsPopup::create()->show();
	}
};
