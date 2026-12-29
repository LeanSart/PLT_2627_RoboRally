//
// Created by npolo on 29/11/2026.
//

#include "CombatEtDegats.h"
#include "ContexteMoteur.h"
#include "state/EvenementJeu.h"
#include "board/Orientation.h"
#include "board/Position.h"
#include "players/Joueur.h"
#include "state/GameState.h"
#include <map>

namespace engines {

namespace {
    bool memePos(board::Position a, board::Position b) {
        return a.PosX == b.PosX && a.PosY == b.PosY;
    }

    board::Orientation orientationOpposee(board::Orientation o) {
        switch (o) {
            case board::Orientation::NORD:  return board::Orientation::SUD;
            case board::Orientation::EST:   return board::Orientation::OUEST;
            case board::Orientation::SUD:   return board::Orientation::NORD;
            case board::Orientation::OUEST: return board::Orientation::EST;
        }
        return board::Orientation::NORD;
    }
} // namespace

void CombatEtDegats::executerTirsLasers(ContexteMoteur& ctx) {
    auto& gs = ctx.state;
    gs.degatsEnAttenteValidation.clear();
    std::map<int, int> touches;

    // 1. Lasers du plateau
    for (int y = 0; y < gs.plateau.getHauteur(); ++y) {
        for (int x = 0; x < gs.plateau.getLargeur(); ++x) {
            board::Position pos{x, y};
            if (auto laser = gs.plateau.getCase(pos).getLaser()) {
                int puissance = (laser->type == board::TypeCase::LASER_SIMPLE) ? 1
                              : (laser->type == board::TypeCase::LASER_DOUBLE ? 2 : 3);
                board::Orientation dir = orientationOpposee(laser->orientation);
                board::Position cur = pos;
                while (gs.plateau.estDansLimites(cur)) {
                    if (players::Joueur* cible = gs.getRobotEn(cur)) {
                        touches[cible->getId()] += puissance;
                        ctx.evenements.push_back({state::TypeEvenement::LASER_TIRE, -1, pos, cur, dir, puissance});
                        break;
                    }
                    if (gs.plateau.passageBloque(cur, dir)) break;
                    cur = cur.avancer(dir);
                }
            }
        }
    }

    // 2. Lasers des robots actifs (non Hors Tension)
    for (const auto& tireur : gs.joueurs) {
        if (!tireur) continue;
        auto r = tireur->getRobot();
        auto t = tireur->getTableau();
        if (tireur->estElimine() || r.estDetruit() || t.horsTensionActif) continue;

        board::Position depart = r.getPosition();
        board::Orientation dir = r.getDirection();
        if (gs.plateau.passageBloque(depart, dir)) continue;

        board::Position cur = depart.avancer(dir);
        while (gs.plateau.estDansLimites(cur)) {
            if (players::Joueur* cible = gs.getRobotEn(cur)) {
                touches[cible->getId()] += 1;
                ctx.evenements.push_back({state::TypeEvenement::LASER_TIRE, tireur->getId(), depart, cur, dir, 1});
                break;
            }
            if (gs.plateau.passageBloque(cur, dir)) break;
            cur = cur.avancer(dir);
        }
    }

    for (const auto& [idJ, nbDegats] : touches) {
        players::Joueur* j = gs.trouverJoueur(idJ);
        if (!j || nbDegats <= 0) continue;
        appliquerDegats(ctx, *j, nbDegats);
    }
}

void CombatEtDegats::appliquerDegats(ContexteMoteur& ctx, players::Joueur& joueur, int nbDegats) {
    auto r = joueur.getRobot();
    if (nbDegats <= 0 || joueur.estElimine() || r.estDetruit()) return;

    auto t2b = joueur.getTableau();
    auto nouveauxVerrous = t2b.ajouterDegats(nbDegats);
    ctx.evenements.push_back({state::TypeEvenement::DEGAT_RECU, joueur.getId(), r.getPosition(), r.getPosition(), r.getDirection(), nbDegats});

    for (int idxPhase : nouveauxVerrous) {
        if (t2b.horsTensionActif && !ctx.paquetProgramme.estVide()) {
            t2b.poserCarte(idxPhase, ctx.paquetProgramme.piocherUne());
            t2b.revelerRegistre(idxPhase);
        }
        ctx.evenements.push_back({state::TypeEvenement::REGISTRE_VERROUILLE, joueur.getId(), r.getPosition(), r.getPosition(), r.getDirection(), idxPhase + 1});
    }
    joueur.setTableau(t2b);

    if (t2b.getDegats() >= 10) {
        detruireRobot(ctx, joueur);
    }
}

void CombatEtDegats::detruireRobot(ContexteMoteur& ctx, players::Joueur& joueur) {
    auto r = joueur.getRobot();
    if (r.estDetruit()) return;

    r.detruire();
    joueur.setRobot(r);

    auto t2b = joueur.getTableau();
    t2b.perdreUneVie();
    joueur.setTableau(t2b);

    if (!joueur.estElimine()) {
        ctx.state.ordreDestructionTour.push_back(joueur.getId());
    }
    ctx.evenements.push_back({state::TypeEvenement::ROBOT_DETRUIT, joueur.getId(), r.getPosition(), r.getPosition(), r.getDirection(), t2b.getVies()});
}

void CombatEtDegats::verifierFinPartieParElimination(state::GameState& state) {
    int vivants = 0;
    int dernierVivant = -1;
    for (const auto& j : state.joueurs) {
        if (j && !j->estElimine()) {
            ++vivants;
            dernierVivant = j->getId();
        }
    }
    if (vivants <= 1 && state.joueurs.size() > 1) {
        state.idGagnant = dernierVivant;
        state.etatTour = state::EtatTour::PARTIE_TERMINEE;
    }
}

std::vector<board::Position> CombatEtDegats::getPositionsRespawnValides(const state::GameState& state, int idJoueur) {
    auto& mutState = const_cast<state::GameState&>(state);
    const players::Joueur* j = mutState.trouverJoueur(idJoueur);
    if (!j) return {};

    board::Position archive = j->getRobot().getArchive();
    if (mutState.getRobotEn(archive) == nullptr && !mutState.plateau.getCase(archive).estPuits()) {
        return {archive};
    }

    std::vector<board::Position> valides;
    for (board::Position adj : mutState.plateau.getCaseAdjacentesValides(archive)) {
        if (mutState.getRobotEn(adj) == nullptr) valides.push_back(adj);
    }
    return valides;
}

std::vector<board::Orientation> CombatEtDegats::getDirectionsRespawnValides(const state::GameState& state, int idJoueur, board::Position pos) {
    auto& mutState = const_cast<state::GameState&>(state);
    const players::Joueur* j = mutState.trouverJoueur(idJoueur);
    if (!j) return {};

    std::vector<board::Orientation> toutes{
        board::Orientation::NORD, board::Orientation::EST,
        board::Orientation::SUD, board::Orientation::OUEST
    };
    if (memePos(pos, j->getRobot().getArchive())) return toutes;

    std::vector<board::Orientation> filtrees;
    for (board::Orientation d : toutes) {
        bool robotEnVue = false;
        board::Position cur = pos;
        for (int dist = 1; dist <= 3; ++dist) {
            if (mutState.plateau.passageBloque(cur, d)) break;
            cur = cur.avancer(d);
            if (!mutState.plateau.estDansLimites(cur)) break;
            if (mutState.getRobotEn(cur) != nullptr) { robotEnVue = true; break; }
        }
        if (!robotEnVue) filtrees.push_back(d);
    }
    return filtrees.empty() ? toutes : filtrees;
}

} // namespace engines