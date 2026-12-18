//
// Created by npolo on 29/11/2026.
//

#include "PaquetCartes.h"
#include "CarteProgramme.h"
#include <algorithm>
#include <random>

namespace players {

    template <typename T>
    void PaquetCartes<T>::initialiser(std::vector<T> cartes) {
        pioche = std::move(cartes);
        defausse.clear();
        melanger();
    }

    template <typename T>
    void PaquetCartes<T>::melanger() {
        static std::mt19937 rng{std::random_device{}()};
        std::shuffle(pioche.begin(), pioche.end(), rng);
    }

    template <typename T>
    bool PaquetCartes<T>::estVide() {
        return pioche.empty() && defausse.empty();
    }

    template <typename T>
    T PaquetCartes<T>::piocherUne() {
        if (pioche.empty() && !defausse.empty()) {
            pioche = std::move(defausse);
            defausse.clear();
            melanger();
        }
        if (pioche.empty()) {
            return T{};
        }
        T carte = std::move(pioche.back());
        pioche.pop_back();
        return carte;
    }

    template <typename T>
    void PaquetCartes<T>::defausser(const T& carte) {
        defausse.push_back(carte);
    }

    template <typename T>
    std::size_t PaquetCartes<T>::taillePioche() {
        return pioche.size();
    }

    template <typename T>
    std::size_t PaquetCartes<T>::tailleDefausse() {
        return defausse.size();
    }

    template <typename T>
    const std::vector<T>& PaquetCartes<T>::getPioche() const { return pioche; }

    template <typename T>
    const std::vector<T>& PaquetCartes<T>::getDefausse() const { return defausse; }

    template <typename T>
    void PaquetCartes<T>::setCartes(std::vector<T> nouvellePioche, std::vector<T> nouvelleDefausse) {
        pioche = std::move(nouvellePioche);
        defausse = std::move(nouvelleDefausse);
    }

    // Instanciation explicite pour que ld trouve PaquetCartes<CarteProgramme>
    template class PaquetCartes<CarteProgramme>;

} // namespace players