//
// Created by npolo on 29/11/2026.
//

#include "MouvementPlateau.h"
#include "CombatEtDegats.h"
#include "ContexteMoteur.h"
#include "EvenementJeu.h"
#include "board/Orientation.h"
#include "board/Position.h"
#include "players/Joueur.h"
#include "state/GameState.h"
#include <cstddef>
#include <vector>

namespace engines {

namespace {
    bool memePos(board::Position a, board::Position b) {
        return a.PosX == b.PosX && a.PosY == b.PosY;
    }

    board::Orientation orientationOpposee(board::Orientation d) {
        switch (d) {
            case board::Orientation::NORD:  return board::Orientation::SUD;
            case board::Orientation::EST:   return board::Orientation::OUEST;
            case board::Orientation::SUD:   return board::Orientation::NORD;
            case board::Orientation::OUEST: return board::Orientation::EST;
        }
        return board::Orientation::NORD;
    }

    board::Orientation directionSortieTapis(const board::ElementCase& tapis) {
        int delta = 0;
        switch (tapis.type) {
            case board::TypeCase::CONV_SIMPLE_RIGHT:
            case board::TypeCase::CONV_DOUBLE_RIGHT:
                delta = +1;
                break;
            case board::TypeCase::CONV_SIMPLE_LEFT:
            case board::TypeCase::CONV_DOUBLE_LEFT:
                delta = -1;
                break;
            default:
                delta = 0;
                break;
        }
        const int idx = (static_cast<int>(tapis.orientation) + delta + 4) % 4;
        return static_cast<board::Orientation>(idx);
    }
bool memePos(board::Position a, board::Position b) {
    return a.PosX == b.PosX && a.PosY == b.PosY;
}
board::Orientation orientationOpposee(board::Orientation d) {
    switch (d) {
        case board::Orientation::NORD:  return board::Orientation::SUD;
        case board::Orientation::EST:   return board::Orientation::OUEST;
        case board::Orientation::SUD:   return board::Orientation::NORD;
        case board::Orientation::OUEST: return board::Orientation::EST;
    }
}
} // namespace

bool MouvementPlateau::tenterPoussee(ContexteMoteur& ctx, players::Joueur& joueur, board::Orientation dir) {
    auto& gs = ctx.state;
    auto r = joueur.getRobot();
    board::Position depart = r.getPosition();
    if (gs.plateau.passageBloque(depart, dir)) return false;

    board::Position cible = depart.avancer(dir);
    if (gs.plateau.estDansLimites(cible)) {
        if (players::Joueur* occupant = gs.getRobotEn(cible)) {
            if (!tenterPoussee(ctx, *occupant, dir)) return false;
            ctx.evenements.push_back({TypeEvenement::ROBOT_POUSSE, occupant->getId(), cible, occupant->getRobot().getPosition(), dir, 0});
        }
    }

    r.setPosition(cible);
    joueur.setRobot(r);
    ctx.evenements.push_back({TypeEvenement::ROBOT_DEPLACE, joueur.getId(), depart, cible, dir, 0});

    if (!gs.plateau.estDansLimites(cible) || gs.plateau.getCase(cible).estPuits()) {
        CombatEtDegats::detruireRobot(ctx, joueur);
    }
    return true;
}

void MouvementPlateau::deplacerSelonCarte(ContexteMoteur& ctx, players::Joueur& joueur, players::TypeMouvement type) {
    auto r = joueur.getRobot();
    switch (type) {
        case players::TypeMouvement::TOURNER_A_DROITE:
            r.tourner(+1);
            joueur.setRobot(r);
            ctx.evenements.push_back({TypeEvenement::ROBOT_PIVOTE, joueur.getId(), r.getPosition(), r.getPosition(), r.getDirection(), +1});
            break;
        case players::TypeMouvement::TOURNER_A_GAUCHE:
            r.tourner(-1);
            joueur.setRobot(r);
            ctx.evenements.push_back({TypeEvenement::ROBOT_PIVOTE, joueur.getId(), r.getPosition(), r.getPosition(), r.getDirection(), -1});
            break;
        case players::TypeMouvement::DEMI_TOUR:
            r.tourner(+2);
            joueur.setRobot(r);
            ctx.evenements.push_back({TypeEvenement::ROBOT_PIVOTE, joueur.getId(), r.getPosition(), r.getPosition(), r.getDirection(), +2});
            break;
        case players::TypeMouvement::RECULER_1_CASE:
            tenterPoussee(ctx, joueur, orientationOpposee(r.getDirection()));
            break;
        case players::TypeMouvement::AVANCER_1_CASE:
        case players::TypeMouvement::AVANCER_2_CASES:
        case players::TypeMouvement::AVANCER_3_CASES: {
            int steps = (type == players::TypeMouvement::AVANCER_1_CASE) ? 1
                      : (type == players::TypeMouvement::AVANCER_2_CASES ? 2 : 3);
            for (int s = 0; s < steps && !joueur.getRobot().estDetruit(); ++s) {
                if (!tenterPoussee(ctx, joueur, joueur.getRobot().getDirection())) break;
            }
            break;
        }
    }
}

void MouvementPlateau::activerTapis(ContexteMoteur& ctx, bool expressSeulement) {
    auto& gs = ctx.state;
    auto estTapisActif = [expressSeulement](board::TypeCase t) {
        bool express = (t >= board::TypeCase::CONV_DOUBLE_STRAIGHT && t <= board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT);
        bool simple  = (t >= board::TypeCase::CONV_SIMPLE_STRAIGHT && t <= board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT);
        return expressSeulement ? express : (express || simple);
    };

    const std::size_t n = gs.joueurs.size();
    std::vector<board::Position> posAct(n), cible(n);
    std::vector<bool> bouge(n, false);

    for (std::size_t i = 0; i < n; ++i) {
        auto r = gs.joueurs[i].getRobot();
        posAct[i] = r.getPosition();
        cible[i] = posAct[i];
        if (gs.joueurs[i].estElimine() || r.estDetruit()) continue;

        if (auto tapis = gs.plateau.getCase(posAct[i]).getTapis(); tapis && estTapisActif(tapis->type)) {
            const board::Orientation dirSortie = directionSortieTapis(*tapis);
            if (!gs.plateau.passageBloque(posAct[i], dirSortie)) {
                cible[i] = posAct[i].avancer(dirSortie);
                bouge[i] = true;
            }
        }
    }

    bool modifie = true;
    while (modifie) {
        modifie = false;
        for (std::size_t i = 0; i < n; ++i) {
            if (!bouge[i]) continue;
            for (std::size_t j = i + 1; j < n; ++j) {
                if (bouge[j] && memePos(cible[i], cible[j])) {
                    cible[i] = posAct[i]; bouge[i] = false;
                    cible[j] = posAct[j]; bouge[j] = false;
                    modifie = true;
                }
            }
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (!bouge[i]) continue;
            for (std::size_t j = 0; j < n; ++j) {
                if (i == j || gs.joueurs[j].estElimine() || gs.joueurs[j].getRobot().estDetruit()) continue;
                if (memePos(cible[i], posAct[j]) && (!bouge[j] || memePos(cible[j], posAct[i]))) {
                    cible[i] = posAct[i]; bouge[i] = false;
                    modifie = true;
                    break;
                }
            }
        }
    }

    for (std::size_t i = 0; i < n; ++i) {
        if (!bouge[i]) continue;
        const board::Orientation dirMouv = directionSortieTapis(*gs.plateau.getCase(posAct[i]).getTapis());
        auto r = gs.joueurs[i].getRobot();
        r.setPosition(cible[i]);
        gs.joueurs[i].setRobot(r);
        ctx.evenements.push_back({TypeEvenement::ROBOT_DEPLACE, gs.joueurs[i].getId(), posAct[i], cible[i], dirMouv, 0});

        if (!gs.plateau.estDansLimites(cible[i]) || gs.plateau.getCase(cible[i]).estPuits()) {
            CombatEtDegats::detruireRobot(ctx, gs.joueurs[i]);
            continue;
        }

        if (auto tapisCible = gs.plateau.getCase(cible[i]).getTapis()) {
            int rot = 0;
            switch (tapisCible->type) {
                case board::TypeCase::CONV_SIMPLE_RIGHT:
                case board::TypeCase::CONV_DOUBLE_RIGHT: rot = +1; break;
                case board::TypeCase::CONV_SIMPLE_LEFT:
                case board::TypeCase::CONV_DOUBLE_LEFT:  rot = -1; break;
                case board::TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT:
                case board::TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT:
                    if (dirMouv != tapisCible->orientation) rot = +1;
                    break;
                case board::TypeCase::CONV_SIMPLE_STRAIGHT_LEFT:
                case board::TypeCase::CONV_DOUBLE_STRAIGHT_LEFT:
                    if (dirMouv != tapisCible->orientation) rot = -1;
                    break;
                default: break;
            }
            if (rot != 0) {
                r.tourner(rot);
                gs.joueurs[i].setRobot(r);
                ctx.evenements.push_back({TypeEvenement::ROBOT_PIVOTE, gs.joueurs[i].getId(), cible[i], cible[i], r.getDirection(), rot});
            }
        }
    }
}

void MouvementPlateau::activerRepoussoirs(ContexteMoteur& ctx) {
    for (auto& j : ctx.state.joueurs) {
        auto r = j.getRobot();
        if (j.estElimine() || r.estDetruit()) continue;
        if (auto rep = ctx.state.plateau.getCase(r.getPosition()).getRepoussoir(ctx.state.phaseCourante)) {
            tenterPoussee(ctx, j, rep->orientation);
        }
    }
}

void MouvementPlateau::activerEngrenages(ContexteMoteur& ctx) {
    for (auto& j : ctx.state.joueurs) {
        auto r = j.getRobot();
        if (j.estElimine() || r.estDetruit()) continue;
        if (auto eng = ctx.state.plateau.getCase(r.getPosition()).getEngrenage()) {
            int rot = (eng->type == board::TypeCase::GEAR_RIGHT) ? +1 : -1;
            r.tourner(rot);
            j.setRobot(r);
            ctx.evenements.push_back({TypeEvenement::ROBOT_PIVOTE, j.getId(), r.getPosition(), r.getPosition(), r.getDirection(), rot});
        }
    }
}

} // namespace engines