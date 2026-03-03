#include "game_state.hpp"

VariableChanges Term::simulate(GameState& gameState){
    VariableChanges changes;
    if (!this->condition->evaluate(gameState) != 0){
        LOG("term.cpp\tsimulate() of TERM " << name << " IS NOT UNLOCKED");
        return changes;
    }
    for(size_t i=0; i<this->expressions.size(); i++){
        changes.add(this->expressions[i].expr->simulate(gameState));
    }
    return changes;
}

/// @brief Returns the insight of a term. Can differ depending on the GameState provided.
/// @param gameState reference to current GameState
/// @param level level of the insight where 0 is root
/// @return vector of DisplayLines, ready to be printed on the screen
std::vector<DisplayLine> Term::insight(GameState& gameState, int level){
    gameState.setCurrentTerm(this->name);
    std::vector<DisplayLine> lines;

    DisplayLine line;
    auto state = getState(gameState);
    if (state == InsightableState::Locked) line.appendTextChunk("TERM IS LOCKED");
    if (state == InsightableState::Inactive) line.appendTextChunk("TERM IS INACTIVE");
    if (state == InsightableState::Blocked) line.appendTextChunk("TERM IS BLOCKED");
    if (state == InsightableState::Unblocked) line.appendTextChunk("TERM IS UNBLOCKED");
    lines.push_back(line);

    auto simulationResultInsight = simulate(gameState).insight(gameState, 0);
    lines.insert(lines.end(), simulationResultInsight.begin(), simulationResultInsight.end());

    /*chunks.push_back(DisplayChunk("Immediate changes:", DisplayType::Text));
    lines.insert(lines.back(), chunks.begin(), chunks.back());
    std::vector<DisplayChunk> simulationChunks = simulationResult.insight(gameState, level);
    chunks.insert(chunks.end(), simulationChunks.begin(), simulationChunks.end());
    chunks.push_back(DisplayChunk("\n", DisplayType::Text));

    chunks.push_back(DisplayChunk("If ", DisplayType::Text));
    std::vector<DisplayChunk> conditionChunks = condition->insight(gameState, level);
    chunks.insert(chunks.end(), conditionChunks.begin(), conditionChunks.end());
    chunks.push_back(DisplayChunk("\n", DisplayType::Text));

    for(size_t i=0; i<expressions.size(); i++){
        std::vector<DisplayChunk> expressionChunks = expressions[i]->insight(gameState, level);
        chunks.insert(chunks.end(), expressionChunks.begin(), expressionChunks.end());
        chunks.push_back(DisplayChunk("\n", DisplayType::Text));
        if (expressions[i]->oper == Operand::If && expressions[i]->isRangeObject())
            gameState.incrementCurrentIndex();
    }*/
    return lines;
}

/// @brief Changes term's condition.
/// @param condition unique_ptr to a Node
void Term::setCondition(std::unique_ptr<Node> condition) {
    this->condition = std::move(condition);
}

/// @brief Expands term's behavior by adding a new expression.
/// @param expression unique_ptr to a Node
void Term::addExpression(Expression expression) {
    this->expressions.insert(this->expressions.end(), std::move(expression));
}

std::set<std::string> Term::getInputs(bool root, std::string function) const{
    if (function == "")
        return inputs;
    if (function == "isUnlocked")
        return dependencies;
    return {};
}

/// @brief Updates set of dependencies, inputs and outputs. These updates will reflect into variables.
void Term::updateSets(){
    LOG("updating sets in term");
    updateDependencies();
    LOG("updating sets in term deps done");
    updateInputs();
    LOG("updating sets in term inputs done");
    updateOutputs();
    updateBlockers();

    for(auto& name : getDependencies()){
        Variable* var = Defs::getVariable(name);
        if (var != nullptr)
            var->addTermAsDependency(this);
    }
    for(auto& name : getInputs(true)){
        Variable* var = Defs::getVariable(name);
        if (var != nullptr)
            var->addTermAsInput(this);
    }
    for(auto& name : getOutputs()){
        Variable* var = Defs::getVariable(name);
        if (var != nullptr)
            var->addTermAsOutput(this);
    }
    for(auto& name : getBlockers()){
        Variable* var = Defs::getVariable(name);
        if (var != nullptr)
            var->addTermAsOutput(this);
    }
    LOG("updated sets");
}

void Term::printSets(){
    std::cout << name << " Sets\n";
    std::cout << "Dependencies: (";
    for(auto& name : getDependencies()){
        std::cout << name;
    }
    std::cout << ")\nInputs: (";
    for(auto& name : getInputs(true)){
        std::cout << name;
    }
    std::cout << ")\n Outputs: (";
    for(auto& name : getOutputs()){
        std::cout << name;
    }
    std::cout << ")\n Blockers: (";
    for(auto& name : getBlockers()){
        std::cout << name;
    }
    std::cout << ")\n";
}

/// @brief Updates term's dependencies set. Dependencies are variables that needs to be unlocked in order for term to be unlocked as well.
void Term::updateDependencies(){
    dependencies.clear();
    auto condDeps = condition->getDependencies();
    dependencies.insert(condDeps.begin(), condDeps.end());
    for (size_t i=0; i<expressions.size(); i++){
        auto exprDeps = expressions[i].expr->getDependencies();
        dependencies.insert(exprDeps.begin(), exprDeps.end());
    }
}

/// @brief Updates term's inputs set. Inputs are variables that can change behavior of such term.
void Term::updateInputs(){
    inputs.clear();
    for (size_t i=0; i<expressions.size(); i++){
        auto exprIns = expressions[i].expr->getInputs(true);
        inputs.insert(exprIns.begin(), exprIns.end());
    }
}

/// @brief Updates term's outputs set. Outputs are variables than can be changed by the term's execution.
void Term::updateOutputs(){
    outputs.clear();
    for (size_t i=0; i<expressions.size(); i++){
        auto exprOuts = expressions[i].expr->getOutputs(true);
        outputs.insert(exprOuts.begin(), exprOuts.end());
    }
}

const std::vector<Expression>& Term::getExpressions() const {
    return expressions;
}

void Term::updateBlockers(){
    LOG("term.cpp\tupdateBlockers name=" << name << "");
    blockers.clear();
    for (size_t i=0; i<expressions.size(); i++){
        auto exprBlocks = expressions[i].expr->getBlockers(true);
        blockers.insert(exprBlocks.begin(), exprBlocks.end());
    }
}

bool Term::isLocked(GameState& gameState) const{
    std::cout << "checking if term is locked " << name << "\n";
    
    if (buttonParent != ""){
        return gameState.isButtonTermUnlocked(buttonParent, name);
    }
    if (processParent != ""){
        return gameState.isProcessTermUnlocked(processParent, name);
    }
    return false;
}

bool Term::isActive(GameState& gameState) const{
    return condition->evaluate(gameState) != 0;
}

bool Term::isBlocked(GameState& gameState) const{
    for (const std::string& var : blockers){
        if (gameState.isVariableBlocked(var))
            return true;
    }
    return false;
}

void Term::bind(){
    for (auto& expr : expressions){
        expr.expr->bind();
    }
}