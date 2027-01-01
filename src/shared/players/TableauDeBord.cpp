//
// Created by npolo on 29/11/2026.
//

#include "TableauDeBord.h"
#include <algorithm>

namespace players {

TableauDeBord::TableauDeBord(int viesInitiales)
    : Point_2_vie(viesInitiales),
      Point_2_degat(0),
      horsTensionActif(false),
      horsTensionAnnonce(false) {
    registresVerrouilles.fill(false);
}

int TableauDeBord::nbCartesADistribuer() const {
    return std::max(0, 9 - Point_2_degat);
}

bool TableauDeBord::poserCarte(int phaseIdx, const CarteProgramme& carte, bool autoriserVerrouille) {
    if (phaseIdx < 0 || phaseIdx >= 5)
        return false;

    if (registresVerrouilles[phaseIdx] && !autoriserVerrouille)
        return false;

    registres[phaseIdx] = carte;
    return true;
}

std::vector<int> TableauDeBord::ajouterDegats(int nb) {
    Point_2_degat = std::min(10, Point_2_degat + nb);
    std::vector<int> nouveauxVerrous;
    int nbVerrous = std::clamp(Point_2_degat - 4, 0, 5);
    for (int i = 4; i >= 5 - nbVerrous; --i) {
        if (!registresVerrouilles[i]) {
            registresVerrouilles[i] = true;
            if (registres[i].has_value()) {
                registres[i]->estCachee = false;
            }
            nouveauxVerrous.push_back(i);
        }
    }
    return nouveauxVerrous;}

std::vector<CarteProgramme> TableauDeBord::reparerDegats() {
    Point_2_degat = std::max(0, Point_2_degat - 1);
    std::vector<CarteProgramme> liberees;
    int nbVerrous = std::clamp(Point_2_degat - 4, 0, 5);
    for (int i = 0; i < 5 - nbVerrous; ++i) {
        if (registresVerrouilles[i]) {
            registresVerrouilles[i] = false;
            if (registres[i].has_value()) {
                registres[i]->estCachee = true;
                liberees.push_back(*registres[i]);
                registres[i].reset();
            }
        }
    }
    return liberees;}

std::vector<CarteProgramme> TableauDeBord::effacerNonVerrouilles() {
    std::vector<CarteProgramme> aDefausser;
    for (int i = 0; i < 5; ++i) {
        if (!registresVerrouilles[i] && registres[i].has_value()) {
            registres[i]->estCachee = true;
            aDefausser.push_back(*registres[i]);
            registres[i].reset();
        }
    }
    return aDefausser;}

std::vector<CarteProgramme> TableauDeBord::viderTousRegistres() {
    std::vector<CarteProgramme> aDefausser;
    for (int i = 0; i < 5; ++i) {
        registresVerrouilles[i] = false;
        if (registres[i].has_value()) {
            registres[i]->estCachee = true;
            aDefausser.push_back(*registres[i]);
            registres[i].reset();
        }
    }
    return aDefausser;}

int TableauDeBord::getVies() const { return Point_2_vie; }

void TableauDeBord::perdreUneVie() {
    if (Point_2_vie > 0) --Point_2_vie;
}

bool TableauDeBord::estElimine() const { return Point_2_vie <= 0; }
int TableauDeBord::getDegats() const { return Point_2_degat; }

void TableauDeBord::setDegats(int d) {
    Point_2_degat = std::clamp(d, 0, 10);
    int nbVerrous = std::clamp(Point_2_degat - 4, 0, 5);
    for (int i = 0; i < 5; ++i) {
        registresVerrouilles[i] = (i >= 5 - nbVerrous);
        if (registres[i].has_value()) {
            registres[i]->estCachee = !registresVerrouilles[i];
        }
    }
}

const std::optional<CarteProgramme>& TableauDeBord::getRegistre(int idx) const {
    static const std::optional<CarteProgramme> vide;
    if (idx < 0 || idx >= 5) return vide;
    return registres[idx];
}

bool TableauDeBord::estVerrouille(int idx) const {
    return (idx >= 0 && idx < 5) ? registresVerrouilles[idx] : false;
}

void TableauDeBord::revelerRegistre(int idx) {
    if (idx >= 0 && idx < 5 && registres[idx].has_value()) {
        registres[idx]->estCachee = false;
    }
}

bool TableauDeBord::estRevele(int idx) const {
    return idx >= 0 && idx < 5 && registres[idx].has_value() && !registres[idx]->estCachee;
}

void TableauDeBord::masquerRegistre(int idx) {
    if (idx >= 0 && idx < 5 && registres[idx].has_value()) {
        registres[idx]->estCachee = true;
    }
}

} // namespace players