#include "MultiplayerScreen.h"
#include "network/NetworkServer.h"
#include "network/NetworkClient.h"

#include <cmath>
#include <memory>

namespace screens {

    namespace {

        void centerText(sf::Text& text, sf::Vector2f pos) {
            const sf::FloatRect r = text.getLocalBounds();
            text.setOrigin(r.left + r.width / 2.f, r.top + r.height / 2.f);
            text.setPosition(pos);
        }

        void initBox(sf::RectangleShape& box, float cx, float y) {
            box.setSize({560.f, 56.f});
            box.setOrigin(280.f, 28.f);
            box.setPosition(cx, y);
            box.setFillColor(sf::Color(30, 30, 30, 210));
            box.setOutlineThickness(2.f);
            box.setOutlineColor(sf::Color::White);
        }

        constexpr float Y_PSEUDO = 260.f;
        constexpr float Y_IP     = 360.f;
        constexpr float Y_PORT   = 450.f;

    } // namespace

    MultiplayerScreen::MultiplayerScreen(render::AppContext& context)
        : Screen(context),
          cx_(context.window.getSize().x / 2.f),
          pseudo_(context.pseudoLocal.empty() ? "Joueur" : context.pseudoLocal),
          titre_("Multijoueur", context.font, 64),
          labelPseudo_("", context.font, 30),
          labelIp_("", context.font, 30),
          labelPort_("", context.font, 30),
          messageErreur_("", context.font, 24),
          btnHeberger_("Heberger une partie", {cx_, 580.f}, context.font, {420.f, 65.f}),
          btnRejoindre_("Rejoindre", {cx_, 670.f}, context.font, {420.f, 65.f}),
          btnRetour_("Retour", {cx_, 780.f}, context.font, {300.f, 60.f}) {

        centerText(titre_, {cx_, 140.f});
        initBox(boxPseudo_, cx_, Y_PSEUDO);
        initBox(boxIp_, cx_, Y_IP);
        initBox(boxPort_, cx_, Y_PORT);
        messageErreur_.setFillColor(sf::Color(255, 100, 100));
        refreshLabels();
    }

    void MultiplayerScreen::refreshLabels() {
        const bool cur = std::fmod(curseurTimer_, 1.f) < 0.5f;
        const auto suffix = [&](ChampActif c) { return (champActif_ == c && cur) ? "_" : " "; };

        labelPseudo_.setString("Pseudo : " + pseudo_ + suffix(ChampActif::PSEUDO));
        centerText(labelPseudo_, {cx_, Y_PSEUDO});

        labelIp_.setString("IP hote : " + ip_ + suffix(ChampActif::IP));
        centerText(labelIp_, {cx_, Y_IP});

        labelPort_.setString("Port : " + portStr_ + suffix(ChampActif::PORT));
        centerText(labelPort_, {cx_, Y_PORT});

        boxPseudo_.setOutlineColor(champActif_ == ChampActif::PSEUDO ? sf::Color(255, 215, 0) : sf::Color::White);
        boxIp_.setOutlineColor(champActif_ == ChampActif::IP ? sf::Color(255, 215, 0) : sf::Color::White);
        boxPort_.setOutlineColor(champActif_ == ChampActif::PORT ? sf::Color(255, 215, 0) : sf::Color::White);

        centerText(messageErreur_, {cx_, 515.f});
    }

    void MultiplayerScreen::actionHeberger() {
        int port = 0;
        try { port = std::stoi(portStr_); } catch (...) { port = 0; }
        if (port < 1024 || port > 65535) {
            messageErreur_.setString("Port invalide (1024 - 65535)");
            return;
        }

        auto srv = std::make_unique<network::NetworkServer>();
        if (!srv->start(static_cast<unsigned short>(port))) {
            messageErreur_.setString("Impossible d'ouvrir le port " + portStr_);
            return;
        }

        ctx.client.reset();
        ctx.server = std::move(srv);
        ctx.role = render::RoleReseau::HOTE;
        ctx.pseudoLocal = pseudo_.empty() ? "Hote" : pseudo_;
        ctx.goTo(ScreenId::LOBBY);
    }

    void MultiplayerScreen::actionRejoindre() {
        int port = 0;
        try { port = std::stoi(portStr_); } catch (...) { port = 0; }
        if (ip_.empty() || port < 1024 || port > 65535) {
            messageErreur_.setString("IP ou port invalide");
            return;
        }

        auto cli = std::make_unique<network::NetworkClient>();
        const std::string nom = pseudo_.empty() ? "Client" : pseudo_;
        if (!cli->connect(ip_, static_cast<unsigned short>(port), nom)) {
            messageErreur_.setString("Connexion impossible a " + ip_ + ":" + portStr_);
            return;
        }

        ctx.server.reset();
        ctx.client = std::move(cli);
        ctx.role = render::RoleReseau::CLIENT;
        ctx.pseudoLocal = nom;
        ctx.goTo(ScreenId::LOBBY);
    }

    void MultiplayerScreen::handleEvent(const sf::Event& event) {
        if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape) {
            ctx.goTo(ScreenId::TITRE);
            return;
        }

        if (event.type == sf::Event::MouseButtonPressed &&
            event.mouseButton.button == sf::Mouse::Left) {
            const sf::Vector2f p = ctx.window.mapPixelToCoords({event.mouseButton.x, event.mouseButton.y});
            if (boxPseudo_.getGlobalBounds().contains(p)) champActif_ = ChampActif::PSEUDO;
            else if (boxIp_.getGlobalBounds().contains(p)) champActif_ = ChampActif::IP;
            else if (boxPort_.getGlobalBounds().contains(p)) champActif_ = ChampActif::PORT;
            else champActif_ = ChampActif::AUCUN_CHAMP;

            if (btnHeberger_.contient(p))  actionHeberger();
            if (btnRejoindre_.contient(p)) actionRejoindre();
            if (btnRetour_.contient(p))    ctx.goTo(ScreenId::TITRE);
        }

        if (event.type == sf::Event::TextEntered && champActif_ != ChampActif::AUCUN_CHAMP) {
            const sf::Uint32 c = event.text.unicode;
            std::string* target = (champActif_ == ChampActif::PSEUDO) ? &pseudo_
                                : (champActif_ == ChampActif::IP) ? &ip_
                                : &portStr_;
            if (c == 8) {
                if (!target->empty()) target->pop_back();
            } else if (c >= 32 && c < 127) {
                const char ch = static_cast<char>(c);
                if (champActif_ == ChampActif::PSEUDO && target->size() < 18 &&
                    (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_' || ch == '-')) {
                    *target += ch;
                } else if (champActif_ == ChampActif::IP && target->size() < 32 &&
                           (std::isdigit(static_cast<unsigned char>(ch)) || ch == '.')) {
                    *target += ch;
                } else if (champActif_ == ChampActif::PORT && target->size() < 5 &&
                           std::isdigit(static_cast<unsigned char>(ch))) {
                    *target += ch;
                }
            }
            refreshLabels();
        }
    }

    void MultiplayerScreen::update(float dt) {
        curseurTimer_ += dt;
        refreshLabels();

        const sf::Vector2f m = ctx.window.mapPixelToCoords(sf::Mouse::getPosition(ctx.window));
        for (Bouton* b : {&btnHeberger_, &btnRejoindre_, &btnRetour_}) {
            b->setHover(b->contient(m));
        }
    }

    void MultiplayerScreen::draw(sf::RenderWindow& window) {
        window.draw(titre_);
        window.draw(boxPseudo_);
        window.draw(boxIp_);
        window.draw(boxPort_);
        window.draw(labelPseudo_);
        window.draw(labelIp_);
        window.draw(labelPort_);
        window.draw(messageErreur_);
        for (const Bouton* b : {&btnHeberger_, &btnRejoindre_, &btnRetour_}) {
            b->draw(window);
        }
    }

    std::string MultiplayerScreen::backgroundPath() const {
        return "assets/background/Conf.jpg";
    }

} // namespace screens