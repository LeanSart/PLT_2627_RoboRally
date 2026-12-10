#include "JoueurIA.h"

namespace players{
    JoueurIA::JoueurIA (players::TableauDeBord t2b, board::Robot robot, NiveauIA Niveau) : Joueur(t2b, robot), niveau(Niveau) {};
}