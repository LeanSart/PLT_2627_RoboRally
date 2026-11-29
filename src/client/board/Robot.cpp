//
// Created by npolo on 29/11/2026.
//

#include "Robot.h"

namespace board {

    Robot::Robot(int idJoueur, Position posDepart, Orientation dirDepart)
        : idJoueur(idJoueur),
          pos(posDepart),
          direction(dirDepart),
          marqueurArchive(posDepart),
          detruit(false) {}

    int Robot::getIdJoueur() const { return idJoueur; }
    Position Robot::getPosition() const { return pos; }
    Orientation Robot::getDirection() const { return direction; }
    Position Robot::getArchive() const { return marqueurArchive; }
    bool Robot::estDetruit() const { return detruit; }

    void Robot::setPosition(Position p) { pos = p; }
    void Robot::setDirection(Orientation dir) { direction = dir; }
    void Robot::setArchive(Position p) { marqueurArchive = p; }

    void Robot::tourner(int quartsHoraires) {
        const int idx = (static_cast<int>(direction) + (quartsHoraires % 4) + 4) % 4;
        direction = static_cast<Orientation>(idx);
    }

    void Robot::detruire() {
        detruit = true;
    }

    void Robot::reapparaitre(Position p, Orientation d) {
        pos = p;
        direction = d;
        detruit = false;
    }

} // namespace board