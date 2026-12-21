#include "JoueurIA.h"

#include <algorithm>
#include <numeric>
#include <random>
#include <vector>

namespace players {

    namespace {

    } // namespace

    JoueurIA::JoueurIA(TableauDeBord t2b, board::Robot robot, NiveauIA niveau)
        : Joueur(std::move(t2b), robot), niveau(niveau) {}

    NiveauIA JoueurIA::getNiveau() const {
        return niveau;
    }

    std::shared_ptr<Joueur> JoueurIA::clone() const {
        return std::make_shared<JoueurIA>(*this);
    }

    bool JoueurIA::estIA() const {
        return true;
    }

    std::array<int, 5> JoueurIA::choisirProgrammation(const board::Plateau& plateau) const {
        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        const auto mainJ = getMain();
        const auto t2b = getTableau();
        const int n = static_cast<int>(mainJ.size());
        if (n <= 0) return indices;

        std::vector<int> dispo(n);
        std::iota(dispo.begin(), dispo.end(), 0);

        // Niveau Facile : choix aleatoire
        if (niveau == Facile) {
            static std::mt19937 rng{std::random_device{}()};
            std::shuffle(dispo.begin(), dispo.end(), rng);
            int k = 0;
            for (int p = 0; p < 5; ++p) {
                if (!t2b.estVerrouille(p) && k < n) {
                    indices[p] = dispo[k++];
                }
            }
            return indices;
        }
        return indices;
    }

    bool JoueurIA::choisirHorsTension() const {
        return false;
    }

    bool JoueurIA::choisirMaintienHorsTension() const {
        return false;
    }

} // namespace players