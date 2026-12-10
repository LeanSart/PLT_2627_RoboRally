//
// Created by npolo on 29/11/2026.
//

#include "GameEngine.h"
#include "CombatEtDegats.h"
#include "MouvementPlateau.h"
#include "ContexteMoteur.h"
#include "../../extern/jsoncpp-1.8.0/json/json.h"

#include <memory>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <set>
#include <string>

namespace engines {

namespace {
bool memePos(board::Position a, board::Position b) {
    return a.PosX == b.PosX && a.PosY == b.PosY;
}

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

// ---------------------------------------------------------------------------
// Sérialisation JSON
// ---------------------------------------------------------------------------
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
    return {v.get("id", 0).asInt(),
            static_cast<players::TypeMouvement>(v.get("type", 0).asInt()),
            v.get("vitesse", 0).asInt(),
            true};
}

Json::Value NiveauToJson(const players::NiveauIA& n) {
    Json::Value v(Json::objectValue);
    v["niveau_ia"] = static_cast<int>(n);
    return v;
} 

players::NiveauIA NiveauFromJson(const int niveau) {
    return {static_cast<players::NiveauIA>(niveau)};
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
 
    Json::Value main(Json::arrayValue);
    for (const auto& c : j.getMain()) main.append(carteToJson(c));
    v["main"] = main;
    return v;
}
 
players::Joueur joueurFromJson(const Json::Value& v) {
    const Json::Value& jr = v["robot"];
    board::Robot robot(v.get("id", 0).asInt(),
                       posFromJson(jr["position"]),
                       static_cast<board::Orientation>(jr.get("direction", 0).asInt()));
    robot.setArchive(posFromJson(jr["archive"]));
    if (jr.get("detruit", false).asBool()) robot.detruire();
 
    const Json::Value& jt = v["tableau"];
    players::TableauDeBord t(jt.get("vies", 3).asInt());
    t.setDegats(jt.get("degats", 0).asInt());   // (re)calcule les verrous éventuels
    t.horsTensionActif = jt.get("horsTensionActif", false).asBool();
    t.horsTensionAnnonce = jt.get("horsTensionAnnonce", false).asBool();
    for (int i = 0; i < 5; ++i) {
        const Json::Value& reg = jt["registres"][static_cast<Json::ArrayIndex>(i)];
        if (reg.isNull()) continue;
        t.poserCarte(i, carteFromJson(reg["carte"]));
        if (reg.get("revele", false).asBool()) t.revelerRegistre(i);
        else t.masquerRegistre(i);
    }
 
    players::Joueur j(t, robot);
    j.setId(v.get("id", 0).asInt());
    j.setName(v.get("nom", "").asString());
    j.setQuaiDepart(v.get("quaiDepart", 0).asInt());
    j.setDernierDrapeauTouche(v.get("dernierDrapeauTouche", 0).asInt());
    j.aValideProgrammation = v.get("aValideProgrammation", false).asBool();
    j.aReponduMaintienHorsTension = v.get("aReponduMaintienHorsTension", true).asBool();
    j.aDeclareHorsTension = v.get("aDeclareHorsTension", false).asBool();
    j.enAttenteRespawn = v.get("enAttenteRespawn", false).asBool();
 
    std::vector<players::CarteProgramme> mainCartes;
    for (const auto& c : v["main"]) mainCartes.push_back(carteFromJson(c));
    j.setMain(std::move(mainCartes));
    return j;
}
 
// Partie "évolutive" d'une partie (section "etat" du fichier de sauvegarde).
// Le plateau et les drapeaux ne sont PAS écrits : ce sont des assets rechargés depuis le fichier plateau.
Json::Value etatToJson(const state::GameState& s,
                       const std::vector<EvenementJeu>& evenements,
                       bool lasersDejaTires) {
    Json::Value e(Json::objectValue);
    e["etatTour"] = static_cast<int>(s.etatTour);
    e["etatPhase"] = static_cast<int>(s.etatPhase);
    e["numeroTour"] = s.numeroTour;
    e["phaseCourante"] = s.phaseCourante;
    e["idGagnant"] = s.idGagnant;
    e["lasersDejaTiresCettePhase"] = lasersDejaTires;
 
    Json::Value ordre(Json::arrayValue);
    for (int id : s.ordreDestructionTour) ordre.append(id);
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
    for (const auto& j : s.joueurs) joueurs.append(joueurToJson(j));
    e["joueurs"] = joueurs;
 
    Json::Value evts(Json::arrayValue);
    for (const auto& ev : evenements) {
        const auto& [type, idJoueur, depart, arrivee, dir, valeur] = ev;
        Json::Value o(Json::objectValue);
        o["type"] = static_cast<int>(type);
        o["joueur"] = idJoueur;
        o["depart"] = posToJson(depart);
        o["arrivee"] = posToJson(arrivee);
        o["direction"] = static_cast<int>(dir);
        o["valeur"] = valeur;
        evts.append(o);
    }
    e["evenements"] = evts;
    return e;
}
 
bool etatFromJson(const Json::Value& e,
                  state::GameState& s,
                  std::vector<EvenementJeu>& evenements,
                  bool& lasersDejaTires) {
    if (!e.isObject() || !e["joueurs"].isArray()) return false;
 
    s.etatTour = static_cast<state::EtatTour>(e.get("etatTour", 0).asInt());
    s.etatPhase = static_cast<state::EtatPhase>(e.get("etatPhase", 0).asInt());
    s.numeroTour = e.get("numeroTour", 1).asInt();
    s.phaseCourante = e.get("phaseCourante", 1).asInt();
    s.idGagnant = e.get("idGagnant", -1).asInt();
    lasersDejaTires = e.get("lasersDejaTiresCettePhase", false).asBool();
 
    s.ordreDestructionTour.clear();
    for (const auto& id : e["ordreDestructionTour"]) s.ordreDestructionTour.push_back(id.asInt());
 
    s.degatsEnAttenteValidation.clear();
    for (const auto& d : e["degatsEnAttenteValidation"]) {
        s.degatsEnAttenteValidation[d.get("joueur", 0).asInt()] = d.get("degats", 0).asInt();
    }
 
    s.joueurs.clear();
    for (const auto& j : e["joueurs"]) s.joueurs.push_back(joueurFromJson(j));
 
    evenements.clear();
    for (const auto& o : e["evenements"]) {
        evenements.push_back({static_cast<TypeEvenement>(o.get("type", 0).asInt()),
                              o.get("joueur", 0).asInt(),
                              posFromJson(o["depart"]),
                              posFromJson(o["arrivee"]),
                              static_cast<board::Orientation>(o.get("direction", 0).asInt()),
                              o.get("valeur", 0).asInt()});
    }
    return true;
}
 
// Les drapeaux sont définis dans le fichier plateau ("flags": [[x, y], ...], coordonnées en base 1,
// l'id du drapeau est son rang dans la liste).
std::vector<board::Drapeau> chargerDrapeaux(const std::string& plateauName) {
    std::vector<board::Drapeau> res;
    std::ifstream ifs("assets/boards/" + plateauName + ".json");
    if (!ifs.is_open()) return res;
 
    Json::Value root;
    Json::CharReaderBuilder builder;
    std::string errs;
    if (!Json::parseFromStream(builder, ifs, &root, &errs)) return res;
 
    int id = 1;
    for (const auto& f : root["flags"]) {
        if (!f.isArray() || f.size() < 2) continue;
        board::Drapeau d = board::Drapeau(id++,board::Position{f[0].asInt() - 1, f[1].asInt() - 1});
        res.push_back(d);
    }
    return res;
}
} // namespace

GameEngine::GameEngine(board::Plateau plateau,
                       std::vector<board::Drapeau> drapeaux,
                       std::vector<players::Joueur> joueurs)
    : lasersDejaTiresCettePhase(false) {
    state.plateau = std::move(plateau);
    state.drapeaux = std::move(drapeaux);
    state.joueurs = std::move(joueurs);
    state.etatTour = state::EtatTour::DISTRIBUTION;
    state.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
    state.numeroTour = 1;
    state.phaseCourante = 1;
    state.idGagnant = -1;

    paquetProgramme.initialiser(creerPaquetParDefaut());

    for (auto& j : state.joueurs) {
        j.setTableau(players::TableauDeBord(3));
        if (auto quai = state.plateau.trouverQuaiDepart(j.getQuaiDepart())) {
            j.setRobot(board::Robot(j.getId(), quai->pos, quai->orientation));
        }
    }
}

GameEngine::GameEngine(state::GameState etatInitial)
    : state(std::move(etatInitial)),
      lasersDejaTiresCettePhase(false) {
    paquetProgramme.initialiser(creerPaquetParDefaut());
}
bool GameEngine::save(file::path savePath) {
Json::Value root(Json::objectValue);
    root["version"] = 1;
 
    // Références vers les assets (rechargés au load)
    root["nb_joueurs"] = static_cast<int>(state.joueurs.size());
    root["plateau"] = plateauNom_.empty() ? state.plateau.nom : plateauNom_;
    root["orientation_plateau"] = orientationPlateau_;
    root["docking_bay"] = dockingBay_;
 
    // État évolutif de la partie
    root["etat"] = etatToJson(state, evenements, lasersDejaTiresCettePhase);
 
    std::ofstream ofs(savePath.string());
    if (!ofs.is_open()) {
        std::cerr << "[Json] Impossible d'ecrire " << savePath.string() << std::endl;
        return false;
    }
    Json::StreamWriterBuilder wb;
    wb["indentation"] = "  ";
    std::unique_ptr<Json::StreamWriter> writer(wb.newStreamWriter());
    writer->write(root, &ofs);
    ofs << std::endl;
    return ofs.good();
}

bool GameEngine::load(file::path savePath) {
    std::ifstream ifs(savePath.string());
    if (!ifs.is_open()) return false;
 
    Json::Value root;
    Json::CharReaderBuilder builder;
    std::string errs;
    if (!Json::parseFromStream(builder, ifs, &root, &errs)) {
        std::cerr << "[Json] Erreur parsing " << savePath.string() << " : " << errs << std::endl;
        return false;
    }
 
    // --- Assets : plateau + drapeaux (toujours rechargés depuis les fichiers du plateau) ---
    const std::string plateauName = root.get("plateau", "").asString();
    const int orientInt = root.get("orientation_plateau", 0).asInt();
    const auto orient = static_cast<board::Orientation>(orientInt);
    const std::string dockingBay = root.get("docking_bay", "Docking_Bay_1").asString();
 
    // On construit tout dans des variables locales : si la lecture échoue, la partie courante reste intacte.
    state::GameState nouvelEtat;
    std::vector<EvenementJeu> nouveauxEvenements;
    bool nouveauLasers = false;
 
    nouvelEtat.plateau.loadPlateau(file::path("assets/boards/" + plateauName + ".json"), orient, file::path("assets/boards/" + dockingBay + ".json"));
    nouvelEtat.drapeaux = chargerDrapeaux(plateauName);
 
    std::vector<players::CarteProgramme> paquet = creerPaquetParDefaut();
 
    if (root.isMember("etat")) {
        // --- Sauvegarde : on restaure l'état évolutif de la partie ---
        if (!etatFromJson(root["etat"], nouvelEtat, nouveauxEvenements, nouveauLasers)) {
            std::cerr << "[Json] Section \"etat\" invalide dans " << savePath.string() << std::endl;
            return false;
        }
 
        // Le contenu interne du paquet n'est pas accessible : on le reconstruit comme
        // "paquet par défaut moins les cartes détenues par les joueurs (mains + registres)".
        std::set<int> cartesDetenues;
        for (const auto& j : nouvelEtat.joueurs) {
            for (const auto& c : j.getMain()) cartesDetenues.insert(c.id);
            const auto t = j.getTableau();
            for (int i = 0; i < 5; ++i) {
                if (const auto& c = t.getRegistre(i)) cartesDetenues.insert(c->id);
            }
        }
        paquet.erase(std::remove_if(paquet.begin(), paquet.end(),
                                    [&](const players::CarteProgramme& c) { return cartesDetenues.count(c.id) > 0; }),
                     paquet.end());
    } else {
        const Json::Value& joueursJson = root["joueurs"];
        int nbJoueurs = root.get("nb_joueurs", 1).asInt();
        if (joueursJson.isArray() && !joueursJson.empty())
            nbJoueurs = static_cast<int>(joueursJson.size());
        nbJoueurs = std::clamp(nbJoueurs, 1, 8);
        nouvelEtat.etatTour = state::EtatTour::DISTRIBUTION;
        nouvelEtat.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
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

            // Lecture de la config du joueur (valeurs par défaut si absente)
            const Json::Value cfg = (joueursJson.isArray() && static_cast<int>(joueursJson.size()) >= i)
                                        ? joueursJson[i - 1]
                                        : Json::Value(Json::objectValue);
            const bool estIA      = cfg.get("ia", false).asBool();
            const std::string nom = cfg.get("nom", "Joueur " + std::to_string(i)).asString();
            const int niveau = cfg.get("niveau_ia", 0).asInt();

            if (estIA) {
                players::JoueurIA j(players::TableauDeBord(3), board::Robot(i, pos, dir), NiveauFromJson(niveau));
                j.setId(i);
                j.setQuaiDepart(i);
                j.setName(nom);
                nouvelEtat.joueurs.push_back(std::move(j));
            } else {
                players::Joueur j(players::TableauDeBord(3), board::Robot(i, pos, dir));
                j.setId(i);
                j.setQuaiDepart(i);
                j.setName(nom);
                nouvelEtat.joueurs.push_back(std::move(j));
            }
        }
    }
 
    state = std::move(nouvelEtat);
    evenements = std::move(nouveauxEvenements);
    lasersDejaTiresCettePhase = nouveauLasers;
    paquetProgramme.initialiser(std::move(paquet));
    plateauNom_ = plateauName;
    orientationPlateau_ = orientInt;
    dockingBay_ = dockingBay;
    return true;
}

ContexteMoteur GameEngine::contexte() {
    return ContexteMoteur{state, paquetProgramme, evenements};
}

const state::GameState& GameEngine::getGameState() const {
    return state;
}

state::GameState GameEngine::getVuePourJoueur(int idJoueur) {
    return state.creerVuePourJoueur(idJoueur);
}

const std::vector<EvenementJeu>& GameEngine::getEvenements() const {
    return evenements;
}

void GameEngine::viderEvenements() {
    evenements.clear();
}

void GameEngine::demarrerNouveauTour() {
    if (state.etatTour == state::EtatTour::PARTIE_TERMINEE) return;
    if (state.etatTour == state::EtatTour::PREPARATION_FIN_TOUR) ++state.numeroTour;

    state.ordreDestructionTour.clear();
    state.degatsEnAttenteValidation.clear();
    lasersDejaTiresCettePhase = false;
    bool quelquunHorsTension = false;

    for (auto& j : state.joueurs) {
        j.aValideProgrammation = false;
        j.aDeclareHorsTension = false;
        j.aReponduMaintienHorsTension = true;
        if (j.estElimine()) continue;

        auto t = j.getTableau();
        auto r = j.getRobot();
        if (t.horsTensionAnnonce) {
            t.horsTensionAnnonce = false;
            t.horsTensionActif = true;
            for (const auto& c : t.viderTousRegistres()) paquetProgramme.defausser(c);
            t.setDegats(0);
            j.setTableau(t);
            evenements.push_back({TypeEvenement::HORS_TENSION_ACTIVE, j.getId(), r.getPosition(), r.getPosition(), r.getDirection(), 1});
        } else if (t.horsTensionActif) {
            j.aReponduMaintienHorsTension = false;
            quelquunHorsTension = true;
        }
    }

    if (quelquunHorsTension) {
        state.etatTour = state::EtatTour::MAINTIEN_HORS_TENSION;
    } else {
        state.etatTour = state::EtatTour::DISTRIBUTION;
        distribuerCartes();
    }
}

bool GameEngine::repondreMaintienHorsTension(int idJoueur, bool resterHorsTension) {
    if (state.etatTour != state::EtatTour::MAINTIEN_HORS_TENSION) return false;
    players::Joueur* j = state.trouverJoueur(idJoueur);
    if (!j || j->aReponduMaintienHorsTension) return false;

    j->aReponduMaintienHorsTension = true;
    auto t = j->getTableau();
    t.horsTensionActif = resterHorsTension;
    if (resterHorsTension) {
        for (const auto& c : t.viderTousRegistres()) paquetProgramme.defausser(c);
        t.setDegats(0);
    }
    j->setTableau(t);
    return true;
}

void GameEngine::distribuerCartes() {
    bool auMoinsUnActif = false;
    for (auto& j : state.joueurs) {
        j.setMain({});
        if (!j.peutProgrammer()) { j.aValideProgrammation = true; continue; }
        auMoinsUnActif = true;
        std::vector<players::CarteProgramme> mainJ;
        for (int i = 0; i < j.getTableau().nbCartesADistribuer(); ++i) {
            mainJ.push_back(paquetProgramme.piocherUne());
        }
        j.setMain(std::move(mainJ));
    }
    state.etatTour = auMoinsUnActif ? state::EtatTour::PROGRAMMATION : state::EtatTour::DECLARATION_HORS_TENSION;
}

bool GameEngine::soumettreProgrammation(int idJoueur, const std::array<int, 5>& indicesDansMain) {
    if (state.etatTour != state::EtatTour::PROGRAMMATION) return false;
    players::Joueur* j = state.trouverJoueur(idJoueur);
    if (!j || !j->peutProgrammer() || j->aValideProgrammation) return false;

    auto mainJ = j->getMain();
    auto t = j->getTableau();

    std::vector<bool> utilise(mainJ.size(), false);
    for (int phase = 0; phase < 5; ++phase) {
        if (t.estVerrouille(phase)) continue;
        int idx = indicesDansMain[phase];
        if (idx < 0 || idx >= static_cast<int>(mainJ.size()) || utilise[idx]) return false;
        utilise[idx] = true;
    }

    for (int phase = 0; phase < 5; ++phase) {
        if (!t.estVerrouille(phase)) {
            t.poserCarte(phase, mainJ[indicesDansMain[phase]]);
            t.masquerRegistre(phase);
        }
    }
    for (std::size_t i = 0; i < mainJ.size(); ++i) {
        if (!utilise[i]) paquetProgramme.defausser(mainJ[i]);
    }
    j->setTableau(t);
    j->setMain({});
    j->aValideProgrammation = true;
    return true;
}

void GameEngine::completerProgrammationAleatoire(int idJoueur) {
    if (state.etatTour != state::EtatTour::PROGRAMMATION) return;
    players::Joueur* j = state.trouverJoueur(idJoueur);
    if (!j || !j->peutProgrammer() || j->aValideProgrammation) return;

    std::array<int, 5> indices{-1, -1, -1, -1, -1};
    int curseur = 0;
    const auto t = j->getTableau();
    const int tailleMain = static_cast<int>(j->getMain().size());
    for (int phase = 0; phase < 5; ++phase) {
        if (!t.estVerrouille(phase) && curseur < tailleMain) {
            indices[phase] = curseur++;
        }
    }
    soumettreProgrammation(idJoueur, indices);
}

bool GameEngine::declarerHorsTension(int idJoueur, bool actif) {
    if (state.etatTour != state::EtatTour::DECLARATION_HORS_TENSION) return false;
    players::Joueur* j = state.trouverJoueur(idJoueur);
    if (!j || !j->peutProgrammer() || j->aDeclareHorsTension) return false;

    auto t = j->getTableau();
    t.horsTensionAnnonce = actif;
    j->setTableau(t);
    j->aDeclareHorsTension = true;
    return true;
}

bool GameEngine::estEnAttenteActionJoueur() const {
    if (state.etatTour == state::EtatTour::MAINTIEN_HORS_TENSION) {
        for (const auto& j : state.joueurs) if (!j.estElimine() && !j.aReponduMaintienHorsTension) return true;
    } else if (state.etatTour == state::EtatTour::PROGRAMMATION) {
        for (const auto& j : state.joueurs) if (j.peutProgrammer() && !j.aValideProgrammation) return true;
    } else if (state.etatTour == state::EtatTour::DECLARATION_HORS_TENSION) {
        for (const auto& j : state.joueurs) if (j.peutProgrammer() && !j.aDeclareHorsTension) return true;
    } else if (state.etatTour == state::EtatTour::EXECUTION_PHASES &&
               state.etatPhase == state::EtatPhase::ETAPE_D_TIRS_LASERS &&
               !state.degatsEnAttenteValidation.empty()) {
        return true;
    } else if (state.etatTour == state::EtatTour::PREPARATION_FIN_TOUR) {
        for (const auto& j : state.joueurs) if (j.enAttenteRespawn) return true;
    }
    return false;
}

void GameEngine::executerEtapeSuivante() {
    if (state.etatTour == state::EtatTour::PARTIE_TERMINEE || estEnAttenteActionJoueur()) return;

    switch (state.etatTour) {
        case state::EtatTour::MAINTIEN_HORS_TENSION:
            state.etatTour = state::EtatTour::DISTRIBUTION;
            [[fallthrough]];
        case state::EtatTour::DISTRIBUTION:
            distribuerCartes();
            break;
        case state::EtatTour::PROGRAMMATION:
            state.etatTour = state::EtatTour::DECLARATION_HORS_TENSION;
            for (auto& j : state.joueurs) if (!j.peutProgrammer()) j.aDeclareHorsTension = true;
            break;
        case state::EtatTour::DECLARATION_HORS_TENSION:
            state.etatTour = state::EtatTour::EXECUTION_PHASES;
            state.phaseCourante = 1;
            state.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
            break;
        case state::EtatTour::EXECUTION_PHASES: {
            auto ctx = contexte();
            switch (state.etatPhase) {
                case state::EtatPhase::ETAPE_A_REVELATION:
                    etapeA_Reveler();
                    state.etatPhase = state::EtatPhase::ETAPE_B_DEPLACEMENT_ROBOTS;
                    break;
                case state::EtatPhase::ETAPE_B_DEPLACEMENT_ROBOTS:
                    etapeB_DeplacerRobots();
                    state.etatPhase = state::EtatPhase::ETAPE_C_ELEMENTS_PLATEAU;
                    break;
                case state::EtatPhase::ETAPE_C_ELEMENTS_PLATEAU:
                    etapeC_ActiverPlateau();
                    lasersDejaTiresCettePhase = false;
                    state.etatPhase = state::EtatPhase::ETAPE_D_TIRS_LASERS;
                    break;
                case state::EtatPhase::ETAPE_D_TIRS_LASERS:
                    if (!lasersDejaTiresCettePhase) {
                        CombatEtDegats::executerTirsLasers(ctx);
                        lasersDejaTiresCettePhase = true;
                    }
                    if (state.degatsEnAttenteValidation.empty()) {
                        CombatEtDegats::verifierFinPartieParElimination(state);
                        lasersDejaTiresCettePhase = false;
                        if (state.etatTour != state::EtatTour::PARTIE_TERMINEE) {
                            state.etatPhase = state::EtatPhase::ETAPE_E_ENREGISTREMENT;
                        }
                    }
                    break;
                case state::EtatPhase::ETAPE_E_ENREGISTREMENT:
                    etapeE_Enregistrer();
                    if (state.idGagnant != -1) {
                        state.etatTour = state::EtatTour::PARTIE_TERMINEE;
                    } else if (state.phaseCourante < 5) {
                        ++state.phaseCourante;
                        state.etatPhase = state::EtatPhase::ETAPE_A_REVELATION;
                    } else {
                        preparerFinDeTour();
                        if (state.etatTour != state::EtatTour::PARTIE_TERMINEE) {
                            state.etatTour = state::EtatTour::PREPARATION_FIN_TOUR;
                        }
                    }
                    break;
            }
            break;
        }
        case state::EtatTour::PREPARATION_FIN_TOUR:
            demarrerNouveauTour();
            break;
        case state::EtatTour::PARTIE_TERMINEE:
            break;
    }
}

void GameEngine::etapeA_Reveler() {
    const int idx = state.phaseCourante - 1;
    for (auto& j : state.joueurs) {
        auto t = j.getTableau();
        auto r = j.getRobot();
        if (!j.estElimine() && !t.horsTensionActif) {
            t.revelerRegistre(idx);
            j.setTableau(t);
            if (const auto& c = t.getRegistre(idx)) {
                evenements.push_back({TypeEvenement::CARTE_REVELEE, j.getId(), r.getPosition(), r.getPosition(), r.getDirection(), c->vitesse});
            }
        }
    }
}

void GameEngine::etapeB_DeplacerRobots() {
    const int idx = state.phaseCourante - 1;
    struct ActionCarte { int idJoueur; players::CarteProgramme carte; };
    std::vector<ActionCarte> actions;

    for (const auto& j : state.joueurs) {
        auto t = j.getTableau();
        if (!j.estElimine() && !j.getRobot().estDetruit() && !t.horsTensionActif) {
            if (const auto& c = t.getRegistre(idx)) actions.push_back({j.getId(), *c});
        }
    }
    std::sort(actions.begin(), actions.end(), [](const ActionCarte& a, const ActionCarte& b) {
        return a.carte.vitesse > b.carte.vitesse;
    });

    auto ctx = contexte();
    for (const auto& act : actions) {
        if (players::Joueur* j = state.trouverJoueur(act.idJoueur);
            j && !j->estElimine() && !j->getRobot().estDetruit()) {
            MouvementPlateau::deplacerSelonCarte(ctx, *j, act.carte.type);
        }
    }
}

void GameEngine::etapeC_ActiverPlateau() {
    auto ctx = contexte();
    MouvementPlateau::activerTapis(ctx, true);
    MouvementPlateau::activerTapis(ctx, false);
    MouvementPlateau::activerRepoussoirs(ctx);
    MouvementPlateau::activerEngrenages(ctx);
}

void GameEngine::etapeE_Enregistrer() {
    const int nbDrapeaux = static_cast<int>(state.drapeaux.size());
    for (auto& j : state.joueurs) {
        auto r = j.getRobot();
        if (j.estElimine() || r.estDetruit()) continue;
        board::Position p = r.getPosition();
        board::Case_Plateau c = state.plateau.getCase(p);

        bool surDrapeau = false;
        for (const auto& d : state.drapeaux) {
            if (!memePos(d.pos, p)) continue;
            surDrapeau = true;
            if (d.id == j.getDernierDrapeauTouche() + 1) {
                j.setDernierDrapeauTouche(d.id);
                evenements.push_back({TypeEvenement::DRAPEAU_TOUCHE, j.getId(), p, p, r.getDirection(), d.id});
                if (j.getDernierDrapeauTouche() >= nbDrapeaux && state.idGagnant == -1) {
                    state.idGagnant = j.getId();
                    evenements.push_back({TypeEvenement::VICTOIRE, j.getId(), p, p, r.getDirection(), d.id});
                }
            }
        }
        if (surDrapeau || c.estReparationSimple() || c.estReparationDouble()) {
            r.setArchive(p);
            j.setRobot(r);
            evenements.push_back({TypeEvenement::ARCHIVE_MAJ, j.getId(), p, p, r.getDirection(), 0});
        }
    }
}

void GameEngine::preparerFinDeTour() {
    for (auto& j : state.joueurs) {
        if (j.estElimine()) continue;
        auto r = j.getRobot();
        auto t = j.getTableau();
        if (!r.estDetruit()) {
            board::Case_Plateau c = state.plateau.getCase(r.getPosition());
            if (c.estReparationSimple() || c.estReparationDouble()) {
                for (const auto& carte : t.reparerDegats()) paquetProgramme.defausser(carte);
                evenements.push_back({TypeEvenement::ROBOT_REPARE, j.getId(), r.getPosition(), r.getPosition(), r.getDirection(), 1});
            }
        }
        for (const auto& carte : t.effacerNonVerrouilles()) paquetProgramme.defausser(carte);
        j.setTableau(t);
        if (r.estDetruit()) j.enAttenteRespawn = true;
    }
    CombatEtDegats::verifierFinPartieParElimination(state);
}

std::vector<board::Position> GameEngine::getPositionsRespawnValides(int idJoueur) {
    return CombatEtDegats::getPositionsRespawnValides(state, idJoueur);
}

std::vector<board::Orientation> GameEngine::getDirectionsRespawnValides(int idJoueur, board::Position pos) {
    return CombatEtDegats::getDirectionsRespawnValides(state, idJoueur, pos);
}

bool GameEngine::choisirRespawn(int idJoueur, board::Position pos, board::Orientation dir, bool horsTensionProchainTour) {
    if (state.etatTour != state::EtatTour::PREPARATION_FIN_TOUR) return false;

    int prochainAttendu = -1;
    for (int idDest : state.ordreDestructionTour) {
        if (const players::Joueur* cand = state.trouverJoueur(idDest); cand && cand->enAttenteRespawn) {
            prochainAttendu = idDest;
            break;
        }
    }
    if (prochainAttendu != -1 && prochainAttendu != idJoueur) return false;

    players::Joueur* j = state.trouverJoueur(idJoueur);
    if (!j || !j->enAttenteRespawn) return false;

    auto posValides = getPositionsRespawnValides(idJoueur);
    if (std::find_if(posValides.begin(), posValides.end(), [&](const board::Position& p){ return memePos(p, pos); }) == posValides.end()) {
        return false;
    }
    auto dirValides = getDirectionsRespawnValides(idJoueur, pos);
    if (std::find(dirValides.begin(), dirValides.end(), dir) == dirValides.end()) return false;

    auto t = j->getTableau();
    for (const auto& c : t.viderTousRegistres()) paquetProgramme.defausser(c);
    t.setDegats(2);
    t.horsTensionActif = false;
    t.horsTensionAnnonce = horsTensionProchainTour;
    j->setTableau(t);

    auto r = j->getRobot();
    r.reapparaitre(pos, dir);
    j->setRobot(r);
    j->enAttenteRespawn = false;

    evenements.push_back({TypeEvenement::ROBOT_REAPPARU, j->getId(), pos, pos, dir, 2});
    return true;
}

} // namespace engines