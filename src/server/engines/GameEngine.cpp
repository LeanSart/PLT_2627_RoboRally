#include "GameEngine.h"
#include "CombatEtDegats.h"
#include "MouvementPlateau.h"
#include "ContexteMoteur.h"
#include "state/Sauvegarde.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <string>

namespace engines {

    namespace {

        bool memePos(board::Position a, board::Position b) {
            return a.PosX == b.PosX && a.PosY == b.PosY;
        }

        std::vector<players::CarteProgramme> creerPaquetParDefaut() {
            std::vector<players::CarteProgramme> cartes;
            int id = 1;
            auto add = [&](players::TypeMouvement t, int count, int baseVitesse, int step) {
                for (int i = 0; i < count; ++i) {
                    cartes.push_back({id++, t, baseVitesse + i * step, true});
                }
            };
            add(players::TypeMouvement::DEMI_TOUR,        6,  10, 10);
            add(players::TypeMouvement::TOURNER_A_GAUCHE, 18, 70, 20);
            add(players::TypeMouvement::TOURNER_A_DROITE, 18, 80, 20);
            add(players::TypeMouvement::RECULER_1_CASE,   6, 430, 10);
            add(players::TypeMouvement::AVANCER_1_CASE,   18, 490, 10);
            add(players::TypeMouvement::AVANCER_2_CASES,  12, 670, 10);
            add(players::TypeMouvement::AVANCER_3_CASES,  6, 790, 10);
            return cartes;}

    } // namespace

    GameEngine::GameEngine(board::Plateau plateau, std::vector<std::shared_ptr<players::Joueur>> joueurs)
        : lasersDejaTiresCettePhase(false) {
        state.plateau = std::move(plateau);
        state.joueurs = std::move(joueurs);
        state.etatTour = state::EtatTour::DISTRIBUTION;
        state.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
        state.numeroTour = 1;
        state.phaseCourante = 1;
        state.idGagnant = -1;

        paquetProgramme.initialiser(creerPaquetParDefaut());

        for (auto& j : state.joueurs) {
            if (!j) continue;
            j->setTableau(players::TableauDeBord(3));
            if (auto quai = state.plateau.trouverQuaiDepart(j->getQuaiDepart())) {
                j->setRobot(board::Robot(j->getId(), quai->pos, quai->orientation));
            }
        }
    }

    GameEngine::GameEngine(state::GameState etatInitial)
        : state(std::move(etatInitial)),
          lasersDejaTiresCettePhase(false) {
        paquetProgramme.initialiser(creerPaquetParDefaut());
    }

    bool GameEngine::save(file::path savePath) {
        return state::Sauvegarde::sauvegarder(savePath, state, paquetProgramme, lasersDejaTiresCettePhase);
    }

    bool GameEngine::load(file::path savePath) {
        if (!state::Sauvegarde::charger(savePath, state, paquetProgramme, lasersDejaTiresCettePhase)) {
            return false;
        }
        savePath_ = std::move(savePath);
        evenements.clear();
        return true;
    }

    void GameEngine::autoSave() {
        if (!savePath_.string().empty() && save(savePath_)) {
            evenements.push_back({
                state::TypeEvenement::PARTIE_SAUVEGARDEE,
                -1,
                {0, 0},
                {0, 0},
                board::Orientation::NORD,
                0
            });
        }
    }

    ContexteMoteur GameEngine::contexte() {
        return ContexteMoteur{state, paquetProgramme, evenements};
    }

    const state::GameState& GameEngine::getGameState() const {
        return state;
    }

    void GameEngine::setGameState(state::GameState newState) {
        state = std::move(newState);
    }

    state::GameState GameEngine::getVuePourJoueur(int idJoueur) {
        return state.creerVuePourJoueur(idJoueur);
    }

    const std::vector<state::EvenementJeu>& GameEngine::getEvenements() const {
        return evenements;
    }

    void GameEngine::viderEvenements() {
        evenements.clear();
    }

    void GameEngine::demarrerNouveauTour() {
        if (state.etatTour == state::EtatTour::PARTIE_TERMINEE) return;
        if (state.etatTour == state::EtatTour::PREPARATION_FIN_TOUR) ++state.numeroTour;

        state.ordreDestructionTour.clear();
        state.degatsEnAttenteValidation.clear();
        lasersDejaTiresCettePhase = false;
        bool quelquunHorsTension = false;

        for (auto& j : state.joueurs) {
            if (!j) continue;
            j->aValideProgrammation = false;
            j->aDeclareHorsTension = false;
            j->aReponduMaintienHorsTension = true;
            if (j->estElimine()) continue;

            auto t = j->getTableau();
            auto r = j->getRobot();
            if (t.horsTensionAnnonce) {
                t.horsTensionAnnonce = false;
                t.horsTensionActif = true;
                for (const auto& c : t.viderTousRegistres()) paquetProgramme.defausser(c);
                t.setDegats(0);
                j->setTableau(t);
                evenements.push_back({state::TypeEvenement::HORS_TENSION_ACTIVE, j->getId(), r.getPosition(), r.getPosition(), r.getDirection(), 1});
            } else if (t.horsTensionActif) {
                j->aReponduMaintienHorsTension = false;
                quelquunHorsTension = true;
            }
        }

        if (quelquunHorsTension) {
            state.etatTour = state::EtatTour::MAINTIEN_HORS_TENSION;
        } else {
            state.etatTour = state::EtatTour::DISTRIBUTION;
            distribuerCartes();
        }
        autoSave();
    }

    void GameEngine::distribuerCartes() {
        bool auMoinsUnActif = false;
        for (auto& j : state.joueurs) {
            if (!j) continue;
            j->setMain({});
            if (!j->peutProgrammer()) { j->aValideProgrammation = true; continue; }
            auMoinsUnActif = true;
            std::vector<players::CarteProgramme> mainJ;
            for (int i = 0; i < j->getTableau().nbCartesADistribuer(); ++i) {
                mainJ.push_back(paquetProgramme.piocherUne());
            }
            j->setMain(std::move(mainJ));
        }
        state.etatTour = auMoinsUnActif ? state::EtatTour::PROGRAMMATION : state::EtatTour::DECLARATION_HORS_TENSION;
    }

    bool GameEngine::soumettreProgrammation(int idJoueur, const std::array<int, 5>& indicesDansMain) {
        if (state.etatTour != state::EtatTour::PROGRAMMATION) return false;
        players::Joueur* j = state.trouverJoueur(idJoueur);
        if (!j || !j->peutProgrammer() || j->aValideProgrammation) return false;

        auto mainJ = j->getMain();
        auto t = j->getTableau();

        std::vector<bool> utilise(mainJ.size(), false);
        for (int phase = 0; phase < 5; ++phase) {
            if (t.estVerrouille(phase)) continue;
            int idx = indicesDansMain[phase];
            if (idx < 0 || idx >= static_cast<int>(mainJ.size()) || utilise[idx]) return false;
            utilise[idx] = true;
        }

        for (int phase = 0; phase < 5; ++phase) {
            if (!t.estVerrouille(phase)) {
                t.poserCarte(phase, mainJ[indicesDansMain[phase]]);
                t.masquerRegistre(phase);
            }
        }
        for (std::size_t i = 0; i < mainJ.size(); ++i) {
            if (!utilise[i]) paquetProgramme.defausser(mainJ[i]);
        }
        j->setTableau(t);
        j->setMain({});
        j->aValideProgrammation = true;
        autoSave();
        return true;
    }

    void GameEngine::completerProgrammationAleatoire(int idJoueur) {
        if (state.etatTour != state::EtatTour::PROGRAMMATION) return;
        players::Joueur* j = state.trouverJoueur(idJoueur);
        if (!j || !j->peutProgrammer() || j->aValideProgrammation) return;

        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        int curseur = 0;
        const auto t = j->getTableau();
        const int tailleMain = static_cast<int>(j->getMain().size());
        for (int phase = 0; phase < 5; ++phase) {
            if (!t.estVerrouille(phase) && curseur < tailleMain) {
                indices[phase] = curseur++;
            }
        }
        soumettreProgrammation(idJoueur, indices);
    }

    bool GameEngine::declarerHorsTension(int idJoueur, bool actif) {
        if (state.etatTour != state::EtatTour::DECLARATION_HORS_TENSION) return false;
        players::Joueur* j = state.trouverJoueur(idJoueur);
        if (!j || !j->peutProgrammer() || j->aDeclareHorsTension) return false;

        auto t = j->getTableau();
        t.horsTensionAnnonce = actif;
        j->setTableau(t);
        j->aDeclareHorsTension = true;
        autoSave();
        return true;
    }

    bool GameEngine::repondreMaintienHorsTension(int idJoueur, bool resterHorsTension) {
        if (state.etatTour != state::EtatTour::MAINTIEN_HORS_TENSION) return false;
        players::Joueur* j = state.trouverJoueur(idJoueur);
        if (!j || j->aReponduMaintienHorsTension) return false;

        j->aReponduMaintienHorsTension = true;
        auto t = j->getTableau();
        t.horsTensionActif = resterHorsTension;
        if (resterHorsTension) {
            for (const auto& c : t.viderTousRegistres()) paquetProgramme.defausser(c);
            t.setDegats(0);
        }
        j->setTableau(t);
        autoSave();
        return true;
    }

    bool GameEngine::estEnAttenteActionJoueur() const {
        if (state.etatTour == state::EtatTour::MAINTIEN_HORS_TENSION) {
            for (const auto& j : state.joueurs) if (!j->estElimine() && !j->aReponduMaintienHorsTension) return true;
        } else if (state.etatTour == state::EtatTour::PROGRAMMATION) {
            for (const auto& j : state.joueurs) if (j->peutProgrammer() && !j->aValideProgrammation) return true;
        } else if (state.etatTour == state::EtatTour::DECLARATION_HORS_TENSION) {
            for (const auto& j : state.joueurs) if (j->peutProgrammer() && !j->aDeclareHorsTension) return true;
        } else if (state.etatTour == state::EtatTour::EXECUTION_PHASES &&
                   state.etatPhase == state::EtatPhase::ETAPE_D_TIRS_LASERS &&
                   !state.degatsEnAttenteValidation.empty()) {
            return true;
        } else if (state.etatTour == state::EtatTour::PREPARATION_FIN_TOUR) {
            for (const auto& j : state.joueurs) if (j->enAttenteRespawn) return true;
        }
        return false;
    }

    void GameEngine::executerEtapeSuivante() {
        if (state.etatTour == state::EtatTour::PARTIE_TERMINEE || estEnAttenteActionJoueur()) return;

        switch (state.etatTour) {
            case state::EtatTour::MAINTIEN_HORS_TENSION:
                state.etatTour = state::EtatTour::DISTRIBUTION;
                [[fallthrough]];
            case state::EtatTour::DISTRIBUTION:
                distribuerCartes();
                break;
            case state::EtatTour::PROGRAMMATION:
                state.etatTour = state::EtatTour::DECLARATION_HORS_TENSION;
                for (auto& j : state.joueurs) {
                    if (!j) continue;
                    if (!j->peutProgrammer()) j->aDeclareHorsTension = true;
                }
                break;
            case state::EtatTour::DECLARATION_HORS_TENSION:
                state.etatTour = state::EtatTour::EXECUTION_PHASES;
                state.phaseCourante = 1;
                state.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
                break;
            case state::EtatTour::EXECUTION_PHASES: {
                auto ctx = contexte();
                switch (state.etatPhase) {
                    case state::EtatPhase::ETAPE_A_REVELATION:
                        etapeA_Reveler();
                        state.etatPhase = state::EtatPhase::ETAPE_B_DEPLACEMENT_ROBOTS;
                        break;
                    case state::EtatPhase::ETAPE_B_DEPLACEMENT_ROBOTS:
                        etapeB_DeplacerRobots();
                        state.etatPhase = state::EtatPhase::ETAPE_C_ELEMENTS_PLATEAU;
                        break;
                    case state::EtatPhase::ETAPE_C_ELEMENTS_PLATEAU:
                        etapeC_ActiverPlateau();
                        lasersDejaTiresCettePhase = false;
                        state.etatPhase = state::EtatPhase::ETAPE_D_TIRS_LASERS;
                        break;
                    case state::EtatPhase::ETAPE_D_TIRS_LASERS:
                        if (!lasersDejaTiresCettePhase) {
                            CombatEtDegats::executerTirsLasers(ctx);
                            lasersDejaTiresCettePhase = true;
                        }
                        if (state.degatsEnAttenteValidation.empty()) {
                            CombatEtDegats::verifierFinPartieParElimination(state);
                            lasersDejaTiresCettePhase = false;
                            if (state.etatTour != state::EtatTour::PARTIE_TERMINEE) {
                                state.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
                            }
                        }
                        break;
                    case state::EtatPhase::ETAPE_E_ENREGISTREMENT:
                        etapeE_Enregistrer();
                        if (state.idGagnant != -1) {
                            state.etatTour = state::EtatTour::PARTIE_TERMINEE;
                        } else if (state.phaseCourante < 5) {
                            ++state.phaseCourante;
                            state.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
                        } else {
                            preparerFinDeTour();
                            if (state.etatTour != state::EtatTour::PARTIE_TERMINEE) {
                                state.etatTour = state::EtatTour::PREPARATION_FIN_TOUR;
                            }
                        }
                        break;
                }
                break;
            }
            case state::EtatTour::PREPARATION_FIN_TOUR:
                demarrerNouveauTour();
                return;
            case state::EtatTour::PARTIE_TERMINEE:
                break;
        }
        autoSave();
    }

    void GameEngine::etapeA_Reveler() {
        const int idx = state.phaseCourante - 1;
        for (auto& j : state.joueurs) {
            if (!j) continue;
            auto t = j->getTableau();
            auto r = j->getRobot();
            if (!j->estElimine() && !t.horsTensionActif) {
                t.revelerRegistre(idx);
                j->setTableau(t);
                if (const auto& c = t.getRegistre(idx)) {
                    evenements.push_back({state::TypeEvenement::CARTE_REVELEE, j->getId(), r.getPosition(), r.getPosition(), r.getDirection(), c->vitesse});
                }
            }
        }
    }

    void GameEngine::etapeB_DeplacerRobots() {
        const int idx = state.phaseCourante - 1;
        struct ActionCarte { int idJoueur; players::CarteProgramme carte; };
        std::vector<ActionCarte> actions;

        for (const auto& j : state.joueurs) {
            auto t = j->getTableau();
            if (!j->estElimine() && !j->getRobot().estDetruit() && !t.horsTensionActif) {
                if (const auto& c = t.getRegistre(idx)) actions.push_back({j->getId(), *c});
            }
        }
        std::sort(actions.begin(), actions.end(), [](const ActionCarte& a, const ActionCarte& b) {
            return a.carte.vitesse > b.carte.vitesse;
        });

        auto ctx = contexte();
        for (const auto& act : actions) {
            if (players::Joueur* j = state.trouverJoueur(act.idJoueur);
                j && !j->estElimine() && !j->getRobot().estDetruit()) {
                MouvementPlateau::deplacerSelonCarte(ctx, *j, act.carte.type);
            }
        }
    }

    void GameEngine::etapeC_ActiverPlateau() {
        auto ctx = contexte();
        MouvementPlateau::activerTapis(ctx, true);
        MouvementPlateau::activerTapis(ctx, false);
        MouvementPlateau::activerRepoussoirs(ctx);
        MouvementPlateau::activerEngrenages(ctx);
    }

    void GameEngine::etapeE_Enregistrer() {
        const int nbDrapeaux = static_cast<int>(state.plateau.Drapeaux.size());
        for (auto& j : state.joueurs) {
            if (!j) continue;
            auto r = j->getRobot();
            if (j->estElimine() || r.estDetruit()) continue;
            board::Position p = r.getPosition();
            board::Case_Plateau c = state.plateau.getCase(p);

            bool surDrapeau = false;
            for (const auto& d : state.plateau.Drapeaux) {
                if (!memePos(d.pos, p)) continue;
                surDrapeau = true;
                if (d.id == j->getDernierDrapeauTouche() + 1) {
                    j->setDernierDrapeauTouche(d.id);
                    evenements.push_back({state::TypeEvenement::DRAPEAU_TOUCHE, j->getId(), p, p, r.getDirection(), d.id});
                    if (j->getDernierDrapeauTouche() >= nbDrapeaux && state.idGagnant == -1) {
                        state.idGagnant = j->getId();
                        evenements.push_back({state::TypeEvenement::VICTOIRE, j->getId(), p, p, r.getDirection(), d.id});
                    }
                }
            }
            if (surDrapeau || c.estReparationSimple() || c.estReparationDouble()) {
                r.setArchive(p);
                j->setRobot(r);
                evenements.push_back({state::TypeEvenement::ARCHIVE_MAJ, j->getId(), p, p, r.getDirection(), 0});
            }
        }
    }

    void GameEngine::preparerFinDeTour() {
        for (auto& j : state.joueurs) {
            if (!j) continue;
            if (j->estElimine()) continue;
            auto r = j->getRobot();
            auto t = j->getTableau();
            if (!r.estDetruit()) {
                board::Case_Plateau c = state.plateau.getCase(r.getPosition());
                if (c.estReparationSimple() || c.estReparationDouble()) {
                    for (const auto& carte : t.reparerDegats()) paquetProgramme.defausser(carte);
                    evenements.push_back({state::TypeEvenement::ROBOT_REPARE, j->getId(), r.getPosition(), r.getPosition(), r.getDirection(), 1});
                }
            }
            for (const auto& carte : t.effacerNonVerrouilles()) paquetProgramme.defausser(carte);
            j->setTableau(t);
            if (r.estDetruit()) j->enAttenteRespawn = true;
        }
        CombatEtDegats::verifierFinPartieParElimination(state);
    }

    std::vector<board::Position> GameEngine::getPositionsRespawnValides(int idJoueur) {
        return CombatEtDegats::getPositionsRespawnValides(state, idJoueur);
    }

    std::vector<board::Orientation> GameEngine::getDirectionsRespawnValides(int idJoueur, board::Position pos) {
        return CombatEtDegats::getDirectionsRespawnValides(state, idJoueur, pos);
    }

    bool GameEngine::choisirRespawn(int idJoueur, board::Position pos, board::Orientation dir, bool horsTensionProchainTour) {
        if (state.etatTour != state::EtatTour::PREPARATION_FIN_TOUR) return false;

        int prochainAttendu = -1;
        for (int idDest : state.ordreDestructionTour) {
            if (const players::Joueur* cand = state.trouverJoueur(idDest); cand && cand->enAttenteRespawn) {
                prochainAttendu = idDest;
                break;
            }
        }
        if (prochainAttendu != -1 && prochainAttendu != idJoueur) return false;

        players::Joueur* j = state.trouverJoueur(idJoueur);
        if (!j || !j->enAttenteRespawn) return false;

        auto posValides = getPositionsRespawnValides(idJoueur);
        if (std::find_if(posValides.begin(), posValides.end(), [&](const board::Position& p){ return memePos(p, pos); }) == posValides.end()) {
            return false;
        }
        auto dirValides = getDirectionsRespawnValides(idJoueur, pos);
        if (std::find(dirValides.begin(), dirValides.end(), dir) == dirValides.end()) return false;

        auto t = j->getTableau();
        for (const auto& c : t.viderTousRegistres()) paquetProgramme.defausser(c);
        t.setDegats(2);
        t.horsTensionActif = false;
        t.horsTensionAnnonce = horsTensionProchainTour;
        j->setTableau(t);

        auto r = j->getRobot();
        r.reapparaitre(pos, dir);
        j->setRobot(r);
        j->enAttenteRespawn = false;

        evenements.push_back({state::TypeEvenement::ROBOT_REAPPARU, j->getId(), pos, pos, dir, 2});
        autoSave();
        return true;
    }

} // namespace engines