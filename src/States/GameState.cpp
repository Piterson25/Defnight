#include "GameState.hpp"

GameState::GameState(float gridSize, sf::RenderWindow &window, GameSettings &gameSettings, SoundEngine &soundEngine,
                     MusicEngine &musicEngine, std::stack<State *> &states, CurrentGame &t_currentGame)
    : State(gridSize, window, gameSettings, soundEngine, musicEngine, states), currentGame(t_currentGame)
{
    this->musicEngine.clearMusic();
    this->musicEngine.addMusic("battle1.ogg");
    this->musicEngine.addMusic("battle2.ogg");
    this->musicEngine.addMusic("battle3.ogg");
    this->musicEngine.addMusic("battle4.ogg");
    this->musicEngine.addMusic("battle5.ogg");
    this->musicEngine.addMusic("battle6.ogg");

    this->floatingTextSystem = new FloatingTextSystem(this->vm);

    std::string mapName = "RUINS";
    switch (currentGame.map) {
        case MAP::RUINS:
            mapName = "RUINS";
            break;
        case MAP::DESOLATION:
            mapName = "DESOLATION";
            break;
        case MAP::PERMAFROST:
            mapName = "PERMAFROST";
            break;
        case MAP::VOLCANO:
            mapName = "VOLCANO";
            break;
    }
    this->tileMap = new TileMap(vm, mapName);

    std::string heroName = "WARRIOR";
    switch (currentGame.hero) {
        case HERO::WARRIOR:
            heroName = "WARRIOR";
            this->player = new Warrior(heroName, vm, this->tileMap->getMapSize().x / 2 - calcX(32, vm),
                                       this->tileMap->getMapSize().y / 2 - calcY(32, vm));
            break;
        case HERO::ARCHER:
            heroName = "ARCHER";
            this->player = new Archer(heroName, vm, this->tileMap->getMapSize().x / 2 - calcX(32, vm),
                                      this->tileMap->getMapSize().y / 2 - calcY(32, vm));
            break;
    }

    std::string difficultyName = "NORMAL";
    float difficultyModifier = 1.0f;
    this->waveBreakLimit = 10.f;
    switch (currentGame.difficulty) {
        case DIFFICULTY::EASY:
            difficultyName = "EASY";
            difficultyModifier = 0.5f;
            break;
        case DIFFICULTY::NORMAL:
            difficultyName = "NORMAL";
            difficultyModifier = 1.0f;
            break;
        case DIFFICULTY::HARD:
            difficultyName = "HARD";
            difficultyModifier = 1.25f;
            break;
        case DIFFICULTY::EXTREME:
            difficultyName = "EXTREME";
            difficultyModifier = 1.5f;
            waveBreakLimit = 3.f;
            break;
    }

    this->playerGUI = new PlayerGUI(this->vm, *this->player, *this->floatingTextSystem, mapName, difficultyName,
                                    this->gameSettings.lang);
    this->playerGUI->setWaveBreakLimit(waveBreakLimit);

    this->viewGame.setSize(sf::Vector2f(static_cast<float>(vm.size.x), static_cast<float>(vm.size.y)));
    this->viewGame.setCenter(this->player->getCenter());

    this->viewHUD.setSize(sf::Vector2f(static_cast<float>(vm.size.x), static_cast<float>(vm.size.y)));
    this->viewHUD.setCenter(sf::Vector2f(static_cast<float>(vm.size.x) / 2.f, static_cast<float>(vm.size.y) / 2.f));

    Random::Init();

    this->dropSystem = new DropSystem(vm, difficultyModifier);

    this->projectileSystem = new ProjectileSystem(vm);
    this->particleSystem = new ParticleSystem(vm);

    this->monsterSystem = new MonsterSystem(vm, *player, this->gridSize, difficultyModifier, *this->playerGUI,
                                            *this->projectileSystem, *this->dropSystem, *this->floatingTextSystem,
                                            this->soundEngine, this->tileMap->getTilesGlobalBounds());

    this->wave = 0;
    this->sumHP = 15;
    this->waveCountdown = 0.f;
    this->gems = 0;

    this->playerGUI->updateGold();

    if (!shader.loadFromFile("shaders/vertex_shader.glsl", "shaders/fragment_shader.glsl")) {
        throw("ERROR - COULDN'T FIND SHADERS");
    }

    shader.setUniform("texture", sf::Shader::CurrentTexture);
    shader.setUniform("time", 0.f);
    shader.setUniform("state", 0);
    if (currentGame.difficulty == DIFFICULTY::EXTREME) {
        shader.setUniform("state", 4);
    }
}

GameState::~GameState()
{
    this->savePlayerData();
    this->musicEngine.clearMusic();
    delete this->playerGUI;
    delete this->player;
    delete this->monsterSystem;
    delete this->projectileSystem;
    delete this->floatingTextSystem;
    delete this->dropSystem;
    delete this->tileMap;
    delete this->particleSystem;
}

void GameState::initGUI()
{
}

void GameState::resetGUI()
{
    this->texts.clear();
    this->text_buttons.clear();
    this->sprites.clear();
    this->sprite_buttons.clear();

    initGUI();
}

void GameState::draw(sf::RenderTarget *target)
{
    if (!target) {
        target = &this->window;
    }
    sf::RenderStates states;
    states.shader = &shader;

    target->setView(this->viewGame);
    this->tileMap->drawMap(*target, states);
    this->monsterSystem->drawShadow(*target);
    this->particleSystem->drawSmallParticles(*target);
    this->tileMap->drawObstacles(*target, states);
    this->monsterSystem->drawTraps(*target, states);
    this->projectileSystem->draw(*target, states);
    this->dropSystem->draw(*target, states);
    this->player->draw(*target, states);
    this->monsterSystem->draw(*target, states);
    this->particleSystem->draw(*target);
    this->player->drawLight(*target);
    this->tileMap->drawLights(*target);
    this->floatingTextSystem->draw(*target);

    target->setView(this->viewHUD);
    this->playerGUI->draw(*target);
    this->floatingTextSystem->drawGui(*target);
}

void GameState::savePlayerData()
{
    PlayerStats::PlayerData playerData{wave,
                                       player->getXP(),
                                       player->getLevel(),
                                       player->getKills(),
                                       player->getDamageDealt(),
                                       player->getDamageTaken(),
                                       static_cast<uint32_t>(player->isDead()),
                                       player->getGold(),
                                       player->getBoughtItems(),
                                       static_cast<uint32_t>(clock.getElapsedTime().asSeconds()) / 60,
                                       1,
                                       static_cast<uint32_t>(currentGame.map == MAP::RUINS),
                                       static_cast<uint32_t>(currentGame.map == MAP::DESOLATION),
                                       static_cast<uint32_t>(currentGame.map == MAP::PERMAFROST),
                                       static_cast<uint32_t>(currentGame.map == MAP::VOLCANO),
                                       static_cast<uint32_t>(currentGame.difficulty == DIFFICULTY::EASY),
                                       static_cast<uint32_t>(currentGame.difficulty == DIFFICULTY::NORMAL),
                                       static_cast<uint32_t>(currentGame.difficulty == DIFFICULTY::HARD),
                                       static_cast<uint32_t>(currentGame.difficulty == DIFFICULTY::EXTREME)};
    PlayerStats::saveStats(playerData);
}

void GameState::update(float dt)
{
    this->updateMousePositions(&this->viewHUD);

    if (this->playerGUI->hasClickedMenu(this->mousePosWindow, this->paused)) {
        if (this->paused) {
            this->musicEngine.pauseMusic();
            this->soundEngine.stopSounds();
        }
        else {
            this->musicEngine.playMusic();
        }
    }

    if (this->playerGUI->hasClickedButtons(this->mousePosWindow, this->soundEngine)) {
        this->unpauseState();
    }

    if (this->player->isDead()) {
        const uint16_t result = this->playerGUI->updateDeathScreenButtons(this->mousePosWindow);
        if (result == 1) {
            this->soundEngine.addSound("button");
            this->endState();
        }
        else if (result == 2) {
            this->soundEngine.addSound("button");
            this->window.close();
        }
    }

    if (!this->playerGUI->isLeveling() && !this->playerGUI->isUpgrading()) {

        if (GameInputHandler::isKeyPressed("Escape", sf::Keyboard::Key::Escape)) {
            this->playerGUI->updatePaused(this->paused);
            if (this->paused) {
                this->musicEngine.pauseMusic();
                this->soundEngine.stopSounds();
            }
            else {
                this->musicEngine.playMusic();
            }
        }
    }

    if (this->playerGUI->isEscape() && (!this->playerGUI->isLeveling() && !this->playerGUI->isUpgrading())) {
        const uint8_t result = this->playerGUI->updateEscapeButton(this->mousePosWindow);
        if (result == 1) {
            this->soundEngine.addSound("button");
            this->endState();
        }
        else if (result == 2) {
            this->soundEngine.addSound("button");
            this->window.close();
        }
        else if (result == 3) {
            this->paused = false;
            this->musicEngine.playMusic();
            this->soundEngine.playSounds();
            this->soundEngine.addSound("button");
        }
        else if (result == 4) {
            this->soundEngine.addSound("button");
            this->states.push(new SettingsState(this->gridSize, this->window, this->gameSettings, this->soundEngine,
                                                this->musicEngine, this->states));
        }
    }

    if (!this->paused) {
        if (!this->player->hasSpawned()) {
            this->player->spawn(dt);
        }
        else {
            this->player->controls(GameInputHandler::keybinds, currentGame.difficulty == DIFFICULTY::EXTREME, dt);
            if (this->player->isSprinting() && this->player->isParticleCooldown(dt)) {
                this->particleSystem->addSmallParticle(this->player->getDownCenter(),
                                                       sf::Vector2f(calcX(8, vm), calcY(8, vm)), gui::WHITE);
            }

            if (this->player->isPunched()) {
                this->player->smashed(dt);
            }

            if (this->player->hasVelocity()) {
                this->player->obstacleCollision(this->tileMap->getTilesGlobalBounds());

                this->player->move();

                this->player->update(dt);

                const bool osY = this->player->getPosition().y <= calcY(200, this->vm) ||
                                 this->player->getPosition().y >= this->tileMap->getMapSize().y - calcY(392, this->vm);
                const bool osX = this->player->getPosition().x <= calcX(608, this->vm) ||
                                 this->player->getPosition().x >= this->tileMap->getMapSize().x - calcX(672, this->vm);

                if (osX && osY) {
                    this->viewGame.setCenter(this->viewGame.getCenter());
                }
                else if (osX) {
                    this->viewGame.setCenter(sf::Vector2f(this->viewGame.getCenter().x, this->player->getCenter().y));
                }
                else if (osY) {
                    this->viewGame.setCenter(sf::Vector2f(this->player->getCenter().x, this->viewGame.getCenter().y));
                }
                else {
                    this->viewGame.setCenter(this->player->getCenter());
                }
            }

            this->player->loadAttack(dt);
            this->player->weaponSound(this->soundEngine);

            if (this->mousePosView.y > calcY(128, this->vm)) {
                if (!this->playerGUI->isShopping() && !this->playerGUI->isBuyingHero() &&
                    !this->playerGUI->isBuyingAbility()) {
                    if (GameInputHandler::isMouseClick()) {
                        this->player->doAttack();
                        if (player->getAttackType() == AttackType::RANGED && player->isAttacking() &&
                            player->getFrame() == 80) {
                            projectileSystem->addArrow(player->getCenter(), 0,
                                                       sf::Vector2f(this->window.mapPixelToCoords(
                                                           sf::Mouse::getPosition(this->window), this->viewGame)),
                                                       0, *this->player, ArrowType::NORMAL);
                            player->setAttacking(false);
                        }
                    }
                    if (this->player->isAbilityActivated()) {
                        this->player->doAbility(this->soundEngine);
                        this->projectileSystem->playerAbility(
                            sf::Vector2f(
                                this->window.mapPixelToCoords(sf::Mouse::getPosition(this->window), this->viewGame)),
                            *this->player);
                        if (this->player->getName() == "HUNTER") {
                            this->monsterSystem->placeTrap(TrapType::NORMAL);
                        }
                        else if (this->player->getName() == "RANGER") {
                            this->monsterSystem->placeTrap(TrapType::DAMAGE_DEALING);
                        }
                        else if (this->player->getName() == "TRAPPER") {
                            this->monsterSystem->placeTrap(TrapType::SCENTED);
                        }
                        this->playerGUI->setAbilityIcon();
                    }
                }
            }
            this->player->spawn(dt);
            this->player->animation(dt);
            this->player->abilityCounter(dt);
            this->playerGUI->updateArmor();
            this->playerGUI->updateReg();
            this->playerGUI->updateAttack();
            this->playerGUI->updateAttackSpeed();
            this->playerGUI->updateSpeed();
            this->playerGUI->updateCriticalChance();
            this->playerGUI->updateAbility(dt);

            if (GameInputHandler::isKeyPressed("E", sf::Keyboard::Key::E)) {
                this->playerGUI->updateIsShopping();
            }
            else if (GameInputHandler::isKeyPressed("R", sf::Keyboard::Key::R)) {
                this->playerGUI->updateIsBuyingHero();
            }

            playerGUI->updateShopBuy(this->mousePosWindow, this->soundEngine);
            playerGUI->updateHeroBuy(this->mousePosWindow, this->soundEngine);

            if (this->player->isUpgraded()) {

                if (GameInputHandler::isKeyPressed("F", sf::Keyboard::Key::F)) {
                    this->playerGUI->updateIsBuyingAbility();
                }

                playerGUI->updateAbilityBuy(this->mousePosWindow, this->soundEngine);
            }
        }

        if (this->waveCountdown < waveBreakLimit) {
            if (currentGame.difficulty != DIFFICULTY::EXTREME) {
                if (this->wave > 0 && this->waveCountdown < 3.f) {
                    shader.setUniform("time", waveCountdown * 0.33f);
                    shader.setUniform("state", 3);
                }
                else if (this->waveCountdown > waveBreakLimit - 3.f) {
                    shader.setUniform("time", (waveBreakLimit - waveCountdown) * 0.33f);
                    shader.setUniform("state", 1);
                }
            }

            this->waveCountdown += dt;

            if (this->playerGUI->hasClickedSkip(mousePosWindow, paused)) {
                this->waveCountdown = waveBreakLimit - 2.f;
            }

            if (this->waveCountdown >= waveBreakLimit) {
                this->monsterSystem->spawnMonsters(this->tileMap->getTilesGlobalBounds(), this->wave);
                if (currentGame.difficulty != DIFFICULTY::EXTREME) {
                    shader.setUniform("state", 2);
                }
            }
            else if (this->waveCountdown > waveBreakLimit - 2.f && this->monsterSystem->isMonsterIDsEmpty()) {
                this->monsterSystem->prepareWave(this->wave, this->sumHP);
                this->playerGUI->updateMonsterCountWave(
                    this->gameSettings.language, this->wave, this->monsterSystem->isBossWave(),
                    this->monsterSystem->monsterIDsSize(), this->soundEngine, this->musicEngine);
            }
        }
        else {
            if (this->monsterSystem->isMonstersEmpty()) {
                this->waveCountdown = 0.f;
                this->monsterSystem->monsterIDsClear();
                this->gems += 5;
            }
            else {
                if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::F3)) {
                    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::G)) {
                        player->setGold(player->getGold() + 5);
                        playerGUI->updateGold();
                        floatingTextSystem->addFloatingText(gui::GOLD, "+5", calcChar(16, vm), calcX(20, vm),
                                                            calcX(96, vm), true);
                        soundEngine.addSound("coin");
                    }
                    else if (GameInputHandler::isKeyPressed("X", sf::Keyboard::Key::X) &&
                             !this->playerGUI->isLeveling() && !this->playerGUI->isUpgrading()) {
                        player->setPendingXP(player->getMaxXP() - player->getPendingXP());
                        player->setLeveling(true);
                    }
                }
                if (player->getAttackType() == AttackType::MELEE) {
                    this->monsterSystem->playerAttack();
                }

                this->monsterSystem->update(this->tileMap->getTilesGlobalBounds(), this->paused,
                                            currentGame.difficulty == DIFFICULTY::EXTREME, dt);
                this->playerGUI->updateBossHP(currentGame.difficulty == DIFFICULTY::EXTREME, dt);
            }
        }

        this->projectileSystem->update(*this->player, *this->playerGUI, *this->particleSystem, *this->monsterSystem,
                                       this->tileMap->getBounds(), this->tileMap->getTilesGlobalBounds(),
                                       *this->floatingTextSystem, this->soundEngine, dt);

        this->dropSystem->update(*this->player, *this->playerGUI, *this->floatingTextSystem, this->soundEngine, dt);

        if (this->player->isDead()) {
            this->paused = true;
            this->player->setRegenerating(false);
            this->playerGUI->updateHP();
        }

        this->playerGUI->updatingHP(this->soundEngine, currentGame.difficulty == DIFFICULTY::EXTREME, dt);
        this->playerGUI->updatingSprint(dt);

        this->soundEngine.update();
        this->musicEngine.update();
    }

    if (this->player->getPendingXP() > 0) {
        if (!this->playerGUI->isLeveling() && !this->playerGUI->isUpgrading() && this->player->levelUp()) {
            this->player->setLeveling(true);
            this->playerGUI->updateLevel(soundEngine);
            paused = true;
        }
        this->playerGUI->updateXP();
    }

    this->playerGUI->update(this->mousePosView, this->waveCountdown, this->monsterSystem->bossHP(), dt);

    this->particleSystem->update(dt);
    this->monsterSystem->explosionAttack(this->particleSystem->getParticlesGlobalBounds());

    this->particleSystem->clearParticlesGlobalBounds();

    this->floatingTextSystem->update(dt);

    GameInputHandler::updateMouseClick();
}
