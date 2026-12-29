#include "Joueur.h"

namespace players {

    Joueur::Joueur(TableauDeBord t2b, board::Robot robot)
        : id(robot.getIdJoueur()),
          nom("Joueur " + std::to_string(robot.getIdJoueur())),
          quaiDepart(robot.getIdJoueur()),
          robot(robot),
          tableau(t2b),
          dernierDrapeauTouche(0),
          aValideProgrammation(false),
          aReponduMaintienHorsTension(false),
          aDeclareHorsTension(false),
          enAttenteRespawn(false) {}

    Joueur::~Joueur() = default;

    std::shared_ptr<Joueur> Joueur::clone() const {
        return std::make_shared<Joueur>(*this);
    }

    bool Joueur::estIA() const {
        return false;
    }

    std::array<int, 5> Joueur::choisirProgrammation(const board::Plateau& /*plateau*/) const {
        std::array<int, 5> indices{-1, -1, -1, -1, -1};
        int curseur = 0;
        const int n = static_cast<int>(mainCartes.size());
        for (int p = 0; p < 5; ++p) {
            if (!tableau.estVerrouille(p) && curseur < n) {
                indices[p] = curseur++;
            }
        }
        return indices;
    }

    bool Joueur::choisirHorsTension() const {
        return false;
    }

    bool Joueur::choisirMaintienHorsTension() const {
        return false;
    }

    bool Joueur::estElimine() const { return tableau.estElimine(); }
    bool Joueur::peutProgrammer() const { return !estElimine() && !tableau.horsTensionActif; }

    int Joueur::getId() const { return id; }
    std::string Joueur::getName() const { return nom; }
    int Joueur::getQuaiDepart() const { return quaiDepart; }
    board::Robot Joueur::getRobot() const { return robot; }
    TableauDeBord Joueur::getTableau() const { return tableau; }
    std::vector<CarteProgramme> Joueur::getMain() const { return mainCartes; }
    int Joueur::getDernierDrapeauTouche() const { return dernierDrapeauTouche; }

    void Joueur::setId(int id) { this->id = id; }
    void Joueur::setName(std::string nom) { this->nom = std::move(nom); }
    void Joueur::setQuaiDepart(int quaiDepart) { this->quaiDepart = quaiDepart; }
    void Joueur::setRobot(board::Robot robot) { this->robot = robot; }
    void Joueur::setTableau(TableauDeBord tableau) { this->tableau = tableau; }
    void Joueur::setMain(std::vector<CarteProgramme> mainCarte) { this->mainCartes = std::move(mainCarte); }
    void Joueur::setDernierDrapeauTouche(int dernierDrapeauTouche) { this->dernierDrapeauTouche = dernierDrapeauTouche; }

} // namespace players