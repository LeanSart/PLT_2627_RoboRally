#include "Plateau.h"
#include <stdexcept>
#include <fstream>
#include <sstream>
#include <memory>
#include "json/json.h"

constexpr int COUNT_ORIENTATION = 4;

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
    Grille.resize(Hauteur, std::vector<Case_Plateau>(Largeur));
}

Orientation Plateau::getOrientation() const {
    return orientation;
}

std::string Plateau::getDockingBay() const {
    return dockingBay;
}

void Plateau::loadPlateau(file::path BoardPath, Orientation orientation_plateau, file::path docking_bayPath) {
    std::ifstream Boardfile(BoardPath.string());
    std::ifstream Docking_bayfile(docking_bayPath.string());
    if (!Boardfile.is_open()) {
        throw std::runtime_error("Impossible d'ouvrir le fichier : " + BoardPath.string());
    }
    if (!Docking_bayfile.is_open()) {
        throw std::runtime_error("Impossible d'ouvrir le fichier : " + docking_bayPath.string());
    }

    Json::Value BoardDataJson;
    Json::Value Docking_bayDataJson;
    try {
        Boardfile >> BoardDataJson;
        Docking_bayfile >> Docking_bayDataJson;
    } catch (const Json::Exception& e) {
        throw std::runtime_error("Erreur de syntaxe JSON : " + std::string(e.what()));
    }

    if (BoardDataJson.isMember("width") && Docking_bayDataJson.isMember("width") &&
        BoardDataJson["width"].asInt() == Docking_bayDataJson["width"].asInt()) {
        Largeur = BoardDataJson["width"].asInt();
    } else {
        throw std::invalid_argument("Le champ 'width' est introuvable ou invalide.");
    }

    int boardHeight = 0;
    if (BoardDataJson.isMember("height") && Docking_bayDataJson.isMember("height")) {
        boardHeight = BoardDataJson["height"].asInt();
        Hauteur = boardHeight + Docking_bayDataJson["height"].asInt();
    } else {
        throw std::invalid_argument("Le champ 'height' est introuvable.");
    }

    std::string grid_json;
    if (BoardDataJson.isMember("grid") && Docking_bayDataJson.isMember("grid")) {
        grid_json = set_Board_Orientation(BoardDataJson["grid"].asString(), orientation_plateau, Largeur, boardHeight)
                    + " " + Docking_bayDataJson["grid"].asString();
    } else {
        throw std::invalid_argument("Le champ 'grid' est introuvable.");
    }

    nom = BoardPath.stem().string();
    orientation = orientation_plateau;
    dockingBay = docking_bayPath.stem().string();

    std::vector<std::string> cell_list;
    std::stringstream ss(grid_json);
    std::string cell;
    while (ss >> cell) {
        cell_list.push_back(cell);
    }

    Grille.clear();
    Grille.assign(Hauteur, std::vector<Case_Plateau>(Largeur));
    int col = 0;
    int row = 0;
    for (const auto& cell_str : cell_list) {
        Case_Plateau current_cell;

        std::vector<std::string> el_list;
        std::stringstream ss2(cell_str);
        std::string el;
        while (std::getline(ss2, el, '_')) {
            if (!el.empty()) el_list.push_back(el);
        }

        for (const auto& elem : el_list) {
            TypeCase Type_Case = TypeCase::CASE_SIMPLE;
            if      (elem.front() == 'a') Type_Case = TypeCase::CASE_SIMPLE;
            else if (elem.front() == 'b') Type_Case = TypeCase::MUR;
            else if (elem.front() == 'c') Type_Case = TypeCase::REPAIR_SITE_SIMPLE;
            else if (elem.front() == 'd') Type_Case = TypeCase::REPAIR_SITE_DOUBLE;
            else if (elem.front() == 'f') Type_Case = TypeCase::CONV_SIMPLE_STRAIGHT;
            else if (elem.front() == 'g') Type_Case = TypeCase::CONV_SIMPLE_RIGHT;
            else if (elem.front() == 'h') Type_Case = TypeCase::CONV_SIMPLE_LEFT;
            else if (elem.front() == 'i') Type_Case = TypeCase::CONV_SIMPLE_STRAIGHT_RIGHT;
            else if (elem.front() == 'j') Type_Case = TypeCase::CONV_SIMPLE_STRAIGHT_LEFT;
            else if (elem.front() == 'k') Type_Case = TypeCase::CONV_DOUBLE_STRAIGHT;
            else if (elem.front() == 'l') Type_Case = TypeCase::CONV_DOUBLE_RIGHT;
            else if (elem.front() == 'm') Type_Case = TypeCase::CONV_DOUBLE_LEFT;
            else if (elem.front() == 'o') Type_Case = TypeCase::CONV_DOUBLE_STRAIGHT_RIGHT;
            else if (elem.front() == 'p') Type_Case = TypeCase::CONV_DOUBLE_STRAIGHT_LEFT;
            else if (elem.front() == 'q') Type_Case = TypeCase::GEAR_RIGHT;
            else if (elem.front() == 'r') Type_Case = TypeCase::GEAR_LEFT;
            else if (elem.front() == 't') Type_Case = TypeCase::PUSHER_EVEN;
            else if (elem.front() == 'u') Type_Case = TypeCase::PUSHER_ODD;
            else if (elem.front() == 'v') Type_Case = TypeCase::LASER_SIMPLE;
            else if (elem.front() == 'x') Type_Case = TypeCase::LASER_DOUBLE;
            else if (elem.front() == 'y') Type_Case = TypeCase::LASER_TRIPLE;
            else if (elem.front() == 'z') Type_Case = TypeCase::WELL;
            else if (elem.front() == '1') Type_Case = TypeCase::START_DOCK_1;
            else if (elem.front() == '2') Type_Case = TypeCase::START_DOCK_2;
            else if (elem.front() == '3') Type_Case = TypeCase::START_DOCK_3;
            else if (elem.front() == '4') Type_Case = TypeCase::START_DOCK_4;
            else if (elem.front() == '5') Type_Case = TypeCase::START_DOCK_5;
            else if (elem.front() == '6') Type_Case = TypeCase::START_DOCK_6;
            else if (elem.front() == '7') Type_Case = TypeCase::START_DOCK_7;
            else if (elem.front() == '8') Type_Case = TypeCase::START_DOCK_8;

            Orientation orientation_case = Orientation::NORD;
            if      (elem.back() == 'E') orientation_case = Orientation::EST;
            else if (elem.back() == 'S') orientation_case = Orientation::SUD;
            else if (elem.back() == 'W') orientation_case = Orientation::OUEST;
            else if (elem.back() == 'N') orientation_case = Orientation::NORD;

            if (row < boardHeight) {
                current_cell.ajouterElement(
                    Type_Case,
                    static_cast<board::Orientation>((static_cast<int>(orientation_case) + static_cast<int>(orientation_plateau)) % COUNT_ORIENTATION)
                );
            } else {
                current_cell.ajouterElement(Type_Case, orientation_case);
            }
        }
        Grille[row][col] = current_cell;
        if (col == (Largeur - 1)) { col = 0; row++; } else { col++; }
        if (row == Hauteur) break;
    }

    Drapeaux.clear();
    if (BoardDataJson.isMember("flags")) {
        int id_drapeau = 1;
        for (const auto& f : BoardDataJson["flags"]) {
            if (!f.isArray() || f.size() < 2) continue;
            int x_drapeau = f[0].asInt() - 1;
            int y_drapeau = f[1].asInt() - 1;
            switch (orientation_plateau) {
            case board::Orientation::NORD:
                Drapeaux.push_back(board::Drapeau{id_drapeau++, board::Position{x_drapeau, y_drapeau}});
                break;
            case board::Orientation::EST:
                Drapeaux.push_back(board::Drapeau{id_drapeau++, board::Position{boardHeight - 1 - y_drapeau, x_drapeau}});
                break;
            case board::Orientation::SUD:
                Drapeaux.push_back(board::Drapeau{id_drapeau++, board::Position{Largeur - 1 - x_drapeau, boardHeight - 1 - y_drapeau}});
                break;
            case board::Orientation::OUEST:
                Drapeaux.push_back(board::Drapeau{id_drapeau++, board::Position{y_drapeau, Largeur - 1 - x_drapeau}});
                break;
            }
        }
    } else {
        throw std::invalid_argument("Le champ 'flags' est introuvable.");
    }
}

std::string Plateau::set_Board_Orientation(std::string Board_grid, Orientation orientation, int Width, int Height) {
    std::vector<std::string> cell_list;
    std::stringstream ss(Board_grid);
    std::string cell;
    while (ss >> cell) {
        cell_list.push_back(cell);
    }

    if (static_cast<int>(cell_list.size()) != Width * Height) {
        throw std::invalid_argument("'grid' ne correspond pas a la taille du plateau");
    }

    std::string output_grid;
    switch (orientation) {
    case EST:
        for (int c = 0; c < Width; ++c) {
            for (int r = Height - 1; r >= 0; --r) {
                if (!output_grid.empty()) output_grid += " ";
                output_grid += cell_list[r * Width + c];
            }
        }
        return output_grid;
    case SUD:
        for (int i = static_cast<int>(cell_list.size()) - 1; i >= 0; --i) {
            if (!output_grid.empty()) output_grid += " ";
            output_grid += cell_list[i];
        }
        return output_grid;
    case OUEST:
        for (int c = Width - 1; c >= 0; --c) {
            for (int r = 0; r < Height; ++r) {
                if (!output_grid.empty()) output_grid += " ";
                output_grid += cell_list[r * Width + c];
            }
        }
        return output_grid;
    default:
        return Board_grid;
    }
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