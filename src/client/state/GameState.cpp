//
// Created by npolo on 29/11/2026.
//

#include "GameState.h"

namespace state {

    namespace {
        bool memePos(board::Position a, board::Position b) {
            return a.PosX == b.PosX && a.PosY == b.PosY;
        }
    } // namespace

    players::Joueur* GameState::trouverJoueur(int idJoueur) const {
        auto& joueursMut = const_cast<std::vector<players::Joueur>&>(joueurs);
        for (auto& j : joueursMut) {
            if (j.getId() == idJoueur) return &j;
        }
        return nullptr;
    }

    players::Joueur* GameState::getRobotEn(board::Position p) const {
        auto& joueursMut = const_cast<std::vector<players::Joueur>&>(joueurs);
        for (auto& j : joueursMut) {
            auto r = j.getRobot();
            if (!j.estElimine() && !r.estDetruit() && memePos(r.getPosition(), p)) {
                return &j;
            }
        }
        return nullptr;
    }

    GameState GameState::creerVuePourJoueur(int idJoueur) const {
        GameState vue = *this;

        for (auto& j : vue.joueurs) {
            if (j.getId() == idJoueur) continue;

            j.setMain({});

            auto t2b = j.getTableau();
            for (int i = 0; i < 5; ++i) {
                const auto& reg = t2b.getRegistre(i);
                if (reg.has_value() && !t2b.estRevele(i) && !t2b.estVerrouille(i)) {
                    players::CarteProgramme dosCarte;
                    dosCarte.id = -1;
                    dosCarte.type = players::TypeMouvement::AVANCER_1_CASE;
                    dosCarte.vitesse = 0;
                    dosCarte.estCachee = true;
                    t2b.poserCarte(i, dosCarte);
                }
            }
            j.setTableau(t2b);
        }
        return vue;
    }

} // namespace state