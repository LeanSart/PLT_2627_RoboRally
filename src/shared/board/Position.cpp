//
// Created by npolo on 29/11/2026.
//

#include "Position.h"

namespace board {

    Position Position::avancer(Orientation d, int dist) {
        switch (d) {
            case Orientation::NORD:  return {PosX, PosY - dist};
            case Orientation::EST:   return {PosX + dist, PosY};
            case Orientation::SUD:   return {PosX, PosY + dist};
            case Orientation::OUEST: return {PosX - dist, PosY};
        }
        return *this;
    }

    Position::Position(int PositionX, int PositionY) : PosX(PositionX), PosY(PositionY) {}

    Position::Position() : PosX(-1), PosY(-1) {}

} // namespace board