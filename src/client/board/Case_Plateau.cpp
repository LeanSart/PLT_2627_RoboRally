//
// Created by npolo on 29/11/2026.
//

#include "Case_Plateau.h"

namespace board {

Case_Plateau::Case_Plateau(Position p) : pos(p) {}

Position Case_Plateau::getPosition() {
    return pos;
}

void Case_Plateau::ajouterElement(TypeCase type, Orientation dir) {
    elements.push_back({type, dir});
}

void Case_Plateau::viderElements() {
    elements.clear();
}

const std::vector<ElementCase>& Case_Plateau::getElements() const {
    return elements;
}

bool Case_Plateau::aUnMur(Orientation dir) {
    for (const auto& e : elements) {
        if (e.type == TypeCase::MUR && e.orientation == dir) return true;
    }
    return false;
}

bool Case_Plateau::estPuits() {
    for (const auto& e : elements) {
        if (e.type == TypeCase::WELL) return true;
    }
    return false;
}

std::optional<ElementCase> Case_Plateau::getTapis() {
    for (const auto& e : elements) {
        if (e.type >= TypeCase::CONV_SIMPLE_STRAIGHT &&
            e.type <= TypeCase::CONV_DOUBLE_STRAIGHT_LEFT) {
            return e;
        }
    }
    return std::nullopt;
}

std::optional<ElementCase> Case_Plateau::getRepoussoir(int phaseCourante) {
    const bool estImpair = (phaseCourante % 2 == 1);
    for (const auto& e : elements) {
        if (e.type == TypeCase::PUSHER_ODD && estImpair) return e;
        if (e.type == TypeCase::PUSHER_EVEN && !estImpair) return e;
    }
    return std::nullopt;
}

std::optional<ElementCase> Case_Plateau::getEngrenage() {
    for (const auto& e : elements) {
        if (e.type == TypeCase::GEAR_RIGHT || e.type == TypeCase::GEAR_LEFT) return e;
    }
    return std::nullopt;
}

std::optional<ElementCase> Case_Plateau::getLaser() {
    for (const auto& e : elements) {
        if (e.type == TypeCase::LASER_SIMPLE ||
            e.type == TypeCase::LASER_DOUBLE ||
            e.type == TypeCase::LASER_TRIPLE) {
            return e;
        }
    }
    return std::nullopt;
}

bool Case_Plateau::estReparationSimple() {
    for (const auto& e : elements) {
        if (e.type == TypeCase::REPAIR_SITE_SIMPLE) return true;
    }
    return false;
}

bool Case_Plateau::estReparationDouble() {
    for (const auto& e : elements) {
        if (e.type == TypeCase::REPAIR_SITE_DOUBLE) return true;
    }
    return false;
}

std::optional<int> Case_Plateau::getNumeroQuaiDepart() {
    for (const auto& e : elements) {
        if (e.type >= TypeCase::START_DOCK_1 && e.type <= TypeCase::START_DOCK_8) {
            return static_cast<int>(e.type) - static_cast<int>(TypeCase::START_DOCK_1) + 1;
        }
    }
    return std::nullopt;
}

} // namespace board