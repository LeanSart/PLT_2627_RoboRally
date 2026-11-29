//
// Created by npolo on 29/11/2026.
//

#include "Plateau.h"
#include <stdexcept>

namespace board {

namespace {
Orientation orientationOpposee(Orientation d) {
    switch (d) {
        case Orientation::NORD:  return Orientation::SUD;
        case Orientation::EST:   return Orientation::OUEST;
        case Orientation::SUD:   return Orientation::NORD;
        case Orientation::OUEST: return Orientation::EST;
    }
    return Orientation::NORD;
}
} // namespace

Plateau::Plateau() : Hauteur(12), Largeur(12), orientation(Orientation::NORD) {
    Grille.resize(Hauteur);
    for (int y = 0; y < Hauteur; ++y) {
        Grille[y].reserve(Largeur);
        for (int x = 0; x < Largeur; ++x) {
            Grille[y].emplace_back(Position{x, y});
            Grille[y].back().ajouterElement(TypeCase::CASE_SIMPLE, Orientation::NORD);
        }
    }
    // Quais de depart par defaut pour eviter un plateau vide
    for (int i = 0; i < 8 && i < Largeur; ++i) {
        auto dock = static_cast<TypeCase>(static_cast<int>(TypeCase::START_DOCK_1) + i);
        Grille[Hauteur - 1][i].ajouterElement(dock, Orientation::NORD);
    }
}

void Plateau::loadPlateau(file::path BoardPath, Orientation orientation_plateau, file::path docking_bayPath) {
    (void)docking_bayPath;
    nom = BoardPath.stem().string();
    orientation = orientation_plateau;
    // Initialise une grille valide 12x12 (a completer avec ton parseur JSON de plateau)
    *this = Plateau();
    nom = BoardPath.stem().string();
    orientation = orientation_plateau;
}

std::string Plateau::set_Board_Orientation(std::string Board_grid, Orientation /*orientation*/, int /*Width*/, int /*Height*/) {
    return Board_grid;
}

int Plateau::getLargeur() const { return Largeur; }
int Plateau::getHauteur() const { return Hauteur; }

bool Plateau::estDansLimites(Position p) const {
    return p.PosX >= 0 && p.PosX < Largeur && p.PosY >= 0 && p.PosY < Hauteur;
}

Case_Plateau Plateau::getCase(Position position) const {
    if (!estDansLimites(position)) {
        throw std::out_of_range("Position hors plateau");
    }
    return Grille[position.PosY][position.PosX];
}

bool Plateau::passageBloque(Position depart, Orientation dir) const {
    if (estDansLimites(depart) && getCase(depart).aUnMur(dir)) {
        return true;
    }
    Position voisine = depart.avancer(dir);
    if (estDansLimites(voisine) && getCase(voisine).aUnMur(orientationOpposee(dir))) {
        return true;
    }
    return false;
}

std::vector<Position> Plateau::getCaseAdjacentesValides(Position centre) const {
    std::vector<Position> resultat;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            Position p{centre.PosX + dx, centre.PosY + dy};
            if (estDansLimites(p) && !getCase(p).estPuits()) {
                resultat.push_back(p);
            }
        }
    }
    return resultat;
}

std::optional<QuaiDepart> Plateau::trouverQuaiDepart(int numero) const {
    for (int y = 0; y < Hauteur; ++y) {
        for (int x = 0; x < Largeur; ++x) {
            Case_Plateau c = Grille[y][x];
            if (auto num = c.getNumeroQuaiDepart(); num && *num == numero) {
                Orientation orient = Orientation::NORD;
                for (const auto& elem : c.getElements()) {
                    if (elem.type >= TypeCase::START_DOCK_1 && elem.type <= TypeCase::START_DOCK_8) {
                        orient = elem.orientation;
                        break;
                    }
                }
                return QuaiDepart{numero, {x, y}, orient};
            }
        }
    }
    return std::nullopt;
}

} // namespace board