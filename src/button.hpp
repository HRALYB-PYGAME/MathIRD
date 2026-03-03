#ifndef button_hpp
#define button_hpp
#include "term.hpp"

class GameState;

class Button : public Insightable{
private:
    std::string name;
    std::vector<std::unique_ptr<Term>> terms;
    std::vector<ConditionalDisplayLine> display;
    ButtonPosition position;
public:
    Button(std::string name): name(name) {};

    // Display
    std::string getDisplay(GameState& gameState);
    void setDisplay(std::unique_ptr<Node> condition, std::string t);

    std::vector<DisplayLine> insight(GameState& gameState, int level) override;
    std::set<std::string> getInputs(bool root, std::string function="") const override;

    // Term
    void addTerm(std::unique_ptr<Term>);
    Term* getTerm(std::string name) const override {
        for(auto& term : terms){
            if (term->getName() == name)
                return term.get();
        }
        return nullptr;
    };
    void updateTermsSets() const{
        LOG("updating button terms sets");
        for(auto& term : terms){
            term->updateSets();
        }
        LOG("updated button terms sets");
    };
    const std::vector<std::unique_ptr<Term>>& getTerms() {return terms;};
    const std::vector<Expression> getExpressions(GameState& gameState) const;

    // Name
    std::string getName() {std::cout << "getting button name\n"; return name;};
    void setName(const std::string& name) {this->name = name;};

    // Position
    ButtonPosition& getPosition() {return position;};
    void setPosition(ButtonPosition pos) {position = pos;};
    void setPosition(int row, int col) {position = {row, col};};

    // State
    bool isLocked(GameState& gameState) const override;
    bool isActive(GameState& gameState) const override;
    bool isBlocked(GameState& gameState) const override;

    VariableChanges simulate(GameState& gameState);
    void bind(){
        for(auto& term : terms){
            term->bind();
        }
    };
};

#endif