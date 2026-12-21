#include "Sauvegarde.h"

#include "board/Orientation.h"
#include "board/Plateau.h"
#include "board/Position.h"
#include "board/Robot.h"
#include "players/CarteProgramme.h"
#include "players/Joueur.h"
#include "players/JoueurIA.h"
#include "players/NiveauIA.h"
#include "players/PaquetCartes.h"
#include "players/TableauDeBord.h"
#include "json/json.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace state {

    namespace {

        std::vector<players::CarteProgramme> creerPaquetParDefaut() {
            std::vector<players::CarteProgramme> cartes;
            int id = 1;
            auto add = [&](players::TypeMouvement t, int count, int baseVitesse, int step) {
                for (int i = 0; i < count; ++i) {
                    cartes.push_back({id++, t, baseVitesse + i * step, true});
                }
            };
            add(players::TypeMouvement::DEMI_TOUR,        6,  10, 10);
            add(players::TypeMouvement::TOURNER_A_GAUCHE, 18, 70, 20);
            add(players::TypeMouvement::TOURNER_A_DROITE, 18, 80, 20);
            add(players::TypeMouvement::RECULER_1_CASE,   6, 430, 10);
            add(players::TypeMouvement::AVANCER_1_CASE,   18, 490, 10);
            add(players::TypeMouvement::AVANCER_2_CASES,  12, 670, 10);
            add(players::TypeMouvement::AVANCER_3_CASES,  6, 790, 10);
            return cartes;
        }

        Json::Value posToJson(board::Position p) {
            Json::Value v(Json::objectValue);
            v["x"] = p.PosX;
            v["y"] = p.PosY;
            return v;
        }

        board::Position posFromJson(const Json::Value& v) {
            return board::Position{v.get("x", 0).asInt(), v.get("y", 0).asInt()};
        }

        Json::Value carteToJson(const players::CarteProgramme& c) {
            Json::Value v(Json::objectValue);
            v["id"] = c.id;
            v["type"] = static_cast<int>(c.type);
            v["vitesse"] = c.vitesse;
            return v;
        }

        players::CarteProgramme carteFromJson(const Json::Value& v) {
            return {
                v.get("id", 0).asInt(),
                static_cast<players::TypeMouvement>(v.get("type", 0).asInt()),
                v.get("vitesse", 0).asInt(),
                true
            };
        }

        Json::Value joueurToJson(const players::Joueur& j) {
            const auto r = j.getRobot();
            const auto t = j.getTableau();

            Json::Value v(Json::objectValue);
            v["id"] = j.getId();
            v["nom"] = j.getName();
            v["quaiDepart"] = j.getQuaiDepart();
            v["dernierDrapeauTouche"] = j.getDernierDrapeauTouche();
            v["aValideProgrammation"] = j.aValideProgrammation;
            v["aReponduMaintienHorsTension"] = j.aReponduMaintienHorsTension;
            v["aDeclareHorsTension"] = j.aDeclareHorsTension;
            v["enAttenteRespawn"] = j.enAttenteRespawn;
            v["ia"] = j.estIA();
            if (const auto* ia = dynamic_cast<const players::JoueurIA*>(&j)) {
                v["niveau_ia"] = static_cast<int>(ia->getNiveau());
            } else {
                v["niveau_ia"] = 0;
            }

            Json::Value robot(Json::objectValue);
            robot["position"] = posToJson(r.getPosition());
            robot["direction"] = static_cast<int>(r.getDirection());
            robot["archive"] = posToJson(r.getArchive());
            robot["detruit"] = r.estDetruit();
            v["robot"] = robot;

            Json::Value tab(Json::objectValue);
            tab["vies"] = t.getVies();
            tab["degats"] = t.getDegats();
            tab["horsTensionActif"] = t.horsTensionActif;
            tab["horsTensionAnnonce"] = t.horsTensionAnnonce;
            Json::Value registres(Json::arrayValue);
            for (int i = 0; i < 5; ++i) {
                Json::Value reg(Json::nullValue);
                if (const auto& c = t.getRegistre(i)) {
                    reg = Json::Value(Json::objectValue);
                    reg["carte"] = carteToJson(*c);
                    reg["verrouille"] = t.estVerrouille(i);
                    reg["revele"] = t.estRevele(i);
                }
                registres.append(reg);
            }
            tab["registres"] = registres;
            v["tableau"] = tab;

            Json::Value mainJson(Json::arrayValue);
            for (const auto& c : j.getMain()) {
                mainJson.append(carteToJson(c));
            }
            v["main"] = mainJson;
            return v;
        }

        std::shared_ptr<players::Joueur> joueurFromJson(const Json::Value& v) {
            const Json::Value& jr = v["robot"];
            board::Robot robot(
                v.get("id", 0).asInt(),
                posFromJson(jr["position"]),
                static_cast<board::Orientation>(jr.get("direction", 0).asInt())
            );
            robot.setArchive(posFromJson(jr["archive"]));
            if (jr.get("detruit", false).asBool()) {
                robot.detruire();
            }

            const Json::Value& jt = v["tableau"];
            players::TableauDeBord t(jt.get("vies", 3).asInt());
            t.horsTensionActif = jt.get("horsTensionActif", false).asBool();
            t.horsTensionAnnonce = jt.get("horsTensionAnnonce", false).asBool();

            for (int i = 0; i < 5; ++i) {
                const Json::Value& reg = jt["registres"][static_cast<Json::ArrayIndex>(i)];
                if (reg.isNull()) continue;
                t.poserCarte(i, carteFromJson(reg["carte"]));
            }
            t.setDegats(jt.get("degats", 0).asInt());
            for (int i = 0; i < 5; ++i) {
                const Json::Value& reg = jt["registres"][static_cast<Json::ArrayIndex>(i)];
                if (reg.isNull()) continue;
                if (reg.get("revele", false).asBool()) t.revelerRegistre(i);
                else t.masquerRegistre(i);
            }

            std::shared_ptr<players::Joueur> j;
            if (v.get("ia", false).asBool()) {
                j = std::make_shared<players::JoueurIA>(
                    t, robot, static_cast<players::NiveauIA>(v.get("niveau_ia", 0).asInt())
                );
            } else {
                j = std::make_shared<players::Joueur>(t, robot);
            }
            j->setId(v.get("id", 0).asInt());
            j->setName(v.get("nom", "").asString());
            j->setQuaiDepart(v.get("quaiDepart", 0).asInt());
            j->setDernierDrapeauTouche(v.get("dernierDrapeauTouche", 0).asInt());
            j->aValideProgrammation = v.get("aValideProgrammation", false).asBool();
            j->aReponduMaintienHorsTension = v.get("aReponduMaintienHorsTension", true).asBool();
            j->aDeclareHorsTension = v.get("aDeclareHorsTension", false).asBool();
            j->enAttenteRespawn = v.get("enAttenteRespawn", false).asBool();

            std::vector<players::CarteProgramme> mainCartes;
            for (const auto& c : v["main"]) {
                mainCartes.push_back(carteFromJson(c));
            }
            j->setMain(std::move(mainCartes));
            return j;
        }

        Json::Value etatToJson(const GameState& s, bool lasersDejaTires) {
            Json::Value e(Json::objectValue);
            e["etatTour"] = static_cast<int>(s.etatTour);
            e["etatPhase"] = static_cast<int>(s.etatPhase);
            e["numeroTour"] = s.numeroTour;
            e["phaseCourante"] = s.phaseCourante;
            e["idGagnant"] = s.idGagnant;
            e["lasersDejaTiresCettePhase"] = lasersDejaTires;

            Json::Value ordre(Json::arrayValue);
            for (int id : s.ordreDestructionTour) {
                ordre.append(id);
            }
            e["ordreDestructionTour"] = ordre;

            Json::Value degats(Json::arrayValue);
            for (const auto& [idJoueur, nb] : s.degatsEnAttenteValidation) {
                Json::Value d(Json::objectValue);
                d["joueur"] = idJoueur;
                d["degats"] = nb;
                degats.append(d);
            }
            e["degatsEnAttenteValidation"] = degats;

            Json::Value joueurs(Json::arrayValue);
            for (const auto& j : s.joueurs) {
                if (j) joueurs.append(joueurToJson(*j));
            }
            e["joueurs"] = joueurs;

            return e;
        }

        bool etatFromJson(const Json::Value& e, GameState& s, bool& lasersDejaTires) {
            if (!e.isObject() || !e["joueurs"].isArray()) return false;

            s.etatTour = static_cast<EtatTour>(e.get("etatTour", 0).asInt());
            s.etatPhase = static_cast<EtatPhase>(e.get("etatPhase", 0).asInt());
            s.numeroTour = e.get("numeroTour", 1).asInt();
            s.phaseCourante = e.get("phaseCourante", 1).asInt();
            s.idGagnant = e.get("idGagnant", -1).asInt();
            lasersDejaTires = e.get("lasersDejaTiresCettePhase", false).asBool();

            s.ordreDestructionTour.clear();
            for (const auto& id : e["ordreDestructionTour"]) {
                s.ordreDestructionTour.push_back(id.asInt());
            }

            s.degatsEnAttenteValidation.clear();
            for (const auto& d : e["degatsEnAttenteValidation"]) {
                s.degatsEnAttenteValidation[d.get("joueur", 0).asInt()] = d.get("degats", 0).asInt();
            }

            s.joueurs.clear();
            for (const auto& j : e["joueurs"]) {
                s.joueurs.push_back(joueurFromJson(j));
            }

            return true;
        }

        Json::Value paquetToJson(const players::PaquetCartes<players::CarteProgramme>& paquet) {
            Json::Value p(Json::objectValue);

            Json::Value piocheJson(Json::arrayValue);
            for (const auto& c : paquet.getPioche()) {
                piocheJson.append(carteToJson(c));
            }
            p["pioche"] = piocheJson;

            Json::Value defausseJson(Json::arrayValue);
            for (const auto& c : paquet.getDefausse()) {
                defausseJson.append(carteToJson(c));
            }
            p["defausse"] = defausseJson;

            return p;
        }

    } // namespace

    bool Sauvegarde::sauvegarder(
        const file::path& chemin,
        const GameState& state,
        const players::PaquetCartes<players::CarteProgramme>& paquet,
        bool lasersDejaTires) {

        Json::Value root(Json::objectValue);
        root["version"] = 1;

        root["nb_joueurs"] = static_cast<int>(state.joueurs.size());
        root["plateau"] = state.plateau.nom;
        root["orientation_plateau"] = static_cast<int>(state.plateau.getOrientation());
        root["docking_bay"] = state.plateau.getDockingBay().empty() ? "Docking_Bay_1" : state.plateau.getDockingBay();

        root["etat"] = etatToJson(state, lasersDejaTires);
        root["paquet"] = paquetToJson(paquet);

        const std::string finalPath = chemin.string();
        const std::string tmpPath = finalPath + ".tmp";

        {
            std::ofstream ofs(tmpPath);
            if (!ofs.is_open()) {
                std::cerr << "[Json] Impossible d'ecrire " << tmpPath << std::endl;
                return false;
            }
            Json::StreamWriterBuilder wb;
            wb["indentation"] = "  ";
            std::unique_ptr<Json::StreamWriter> writer(wb.newStreamWriter());
            writer->write(root, &ofs);
            ofs << std::endl;
            if (!ofs.good()) {
                ofs.close();
                std::remove(tmpPath.c_str());
                return false;
            }
        }

        if (std::rename(tmpPath.c_str(), finalPath.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            std::cerr << "[Json] Echec du renommage vers " << finalPath << std::endl;
            return false;
        }
        return true;
    }

    bool Sauvegarde::charger(
        const file::path& chemin,
        GameState& state,
        players::PaquetCartes<players::CarteProgramme>& paquet,
        bool& lasersDejaTires) {

        std::ifstream ifs(chemin.string());
        if (!ifs.is_open()) return false;

        Json::Value root;
        Json::CharReaderBuilder builder;
        std::string errs;
        if (!Json::parseFromStream(builder, ifs, &root, &errs)) {
            std::cerr << "[Json] Erreur parsing " << chemin.string() << " : " << errs << std::endl;
            return false;
        }

        const std::string plateauName = root.get("plateau", "").asString();
        const int orientInt = root.get("orientation_plateau", 0).asInt();
        const auto orient = static_cast<board::Orientation>(orientInt);
        const std::string dockingBay = root.get("docking_bay", "Docking_Bay_1").asString();

        GameState nouvelEtat;
        bool nouveauLasers = false;

        try {
            nouvelEtat.plateau.loadPlateau(
                file::path("assets/boards/" + plateauName + ".json"),
                orient,
                file::path("assets/boards/" + dockingBay + ".json")
            );
        } catch (const std::exception& e) {
            std::cerr << "[Sauvegarde] Erreur chargement plateau : " << e.what() << std::endl;
            return false;
        }

        if (root.isMember("etat")) {
            if (!etatFromJson(root["etat"], nouvelEtat, nouveauLasers)) {
                std::cerr << "[Json] Section \"etat\" invalide dans " << chemin.string() << std::endl;
                return false;
            }

            if (root.isMember("paquet") &&
                root["paquet"].isObject() &&
                root["paquet"]["pioche"].isArray() &&
                root["paquet"]["defausse"].isArray()) {
                std::vector<players::CarteProgramme> pioche, defausse;
                for (const auto& c : root["paquet"]["pioche"]) {
                    pioche.push_back(carteFromJson(c));
                }
                for (const auto& c : root["paquet"]["defausse"]) {
                    defausse.push_back(carteFromJson(c));
                }
                paquet.setCartes(std::move(pioche), std::move(defausse));
            } else {
                // Compatibilite avec d'anciennes sauvegardes sans section "paquet"
                std::vector<players::CarteProgramme> cartes = creerPaquetParDefaut();
                std::set<int> cartesDetenues;
                for (const auto& j : nouvelEtat.joueurs) {
                    if (!j) continue;
                    for (const auto& c : j->getMain()) cartesDetenues.insert(c.id);
                    const auto t = j->getTableau();
                    for (int i = 0; i < 5; ++i) {
                        if (const auto& c = t.getRegistre(i)) cartesDetenues.insert(c->id);
                    }
                }
                cartes.erase(
                    std::remove_if(cartes.begin(), cartes.end(),
                                   [&](const players::CarteProgramme& c) { return cartesDetenues.count(c.id) > 0; }),
                    cartes.end()
                );
                paquet.initialiser(std::move(cartes));
            }
        } else {
            // Nouvelle partie creee depuis ConfigScreen (pas encore de section "etat")
            const Json::Value& joueursJson = root["joueurs"];
            int nbJoueurs = root.get("nb_joueurs", 1).asInt();
            if (joueursJson.isArray() && !joueursJson.empty()) {
                nbJoueurs = static_cast<int>(joueursJson.size());
            }
            nbJoueurs = std::clamp(nbJoueurs, 1, 8);

            nouvelEtat.etatTour = EtatTour::DISTRIBUTION;
            nouvelEtat.etatPhase = EtatPhase::ETAPE_A_REVELATION;
            nouvelEtat.numeroTour = 1;
            nouvelEtat.phaseCourante = 1;
            nouvelEtat.idGagnant = -1;

            for (int i = 1; i <= nbJoueurs; ++i) {
                board::Position pos{i - 1, nouvelEtat.plateau.getHauteur() - 1};
                board::Orientation dir = board::Orientation::NORD;
                if (auto quai = nouvelEtat.plateau.trouverQuaiDepart(i)) {
                    pos = quai->pos;
                    dir = quai->orientation;
                }

                const Json::Value cfg = (joueursJson.isArray() && static_cast<int>(joueursJson.size()) >= i)
                                            ? joueursJson[i - 1]
                                            : Json::Value(Json::objectValue);

                std::shared_ptr<players::Joueur> j;
                if (cfg.get("ia", false).asBool()) {
                    j = std::make_shared<players::JoueurIA>(
                        players::TableauDeBord(3),
                        board::Robot(i, pos, dir),
                        static_cast<players::NiveauIA>(cfg.get("niveau_ia", 0).asInt())
                    );
                } else {
                    j = std::make_shared<players::Joueur>(
                        players::TableauDeBord(3),
                        board::Robot(i, pos, dir)
                    );
                }

                j->setId(i);
                j->setQuaiDepart(i);
                j->setName(cfg.get("nom", "Joueur " + std::to_string(i)).asString());
                nouvelEtat.joueurs.push_back(std::move(j));
            }

            paquet.initialiser(creerPaquetParDefaut());
        }

        state = std::move(nouvelEtat);
        lasersDejaTires = nouveauLasers;
        return true;
    }

} // namespace state