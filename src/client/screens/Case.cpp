#include "Case.h"

namespace screens {
    inline void centerText(sf::Text& text, sf::Vector2f pos) {
        const sf::FloatRect r = text.getLocalBounds();
        text.setOrigin(r.left + r.width / 2.f, r.top + r.height / 2.f);
        text.setPosition(pos);
    }
    Case::Case(const sf::Font& font, sf::Vector2f size)
        : rect(size), text("", font, 28) {
        rect.setOrigin(size / 2.f);
        rect.setOutlineThickness(2.f);
        refreshColors();
    }
    void Case::setPos(sf::Vector2f center) {
        centre = center;
        rect.setPosition(center);
        centerText(text, center);
    }
    void Case::setLabel(const std::string& s) {
        text.setString(s);
        centerText(text, centre);
    }
    void Case::setHover(bool h) { hover = h; refreshColors(); }
    void Case::setActive(bool a) { actif = a; refreshColors(); }
    bool Case::contient(sf::Vector2f p) const { return actif && rect.getGlobalBounds().contains(p); }
    void Case::refreshColors() {
        const sf::Uint8 a = actif ? 255 : 90;
        rect.setFillColor(hover && actif ? sf::Color(80, 80, 80, 220) : sf::Color(30, 30, 30, 200));
        rect.setOutlineColor(sf::Color(255, 255, 255, a));
        text.setFillColor(sf::Color(255, 255, 255, a));
    }
    void Case::draw(sf::RenderWindow& window) const {
        window.draw(rect);
        window.draw(text);
    }
}