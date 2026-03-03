#include "game_state.hpp"
#include <iostream>
#include <algorithm>
#include <execinfo.h>

// helper to print backtrace for debugging
static void printStackTrace(){
    void* callstack[128];
    int frames = backtrace(callstack, 128);
    char** strs = backtrace_symbols(callstack, frames);
    std::cout << "Stack trace:\n";
    for(int i = 0; i < frames; ++i) {
        std::cout << strs[i] << "\n";
    }
    free(strs);
}

GameState::GameState() : currentInsight(),
    currentSeed(0),
    currentTerm(),
    currentIndex(0)
{
}

TermEntry::TermEntry(){
    lock();
}


GameState::~GameState(){
}

double GameState::getTotalScore() const{
    double score = 0;
    for (auto& [name, varEntry] : variables){
        Variable* var = Defs::getVariable(name);
        if (var != nullptr)
            score += var->getScoreParams().getScore(varEntry.value);
    }
    return score;
}

void GameState::applyDelta(std::string var, double delta){
    LOG("game_state.cpp\tapplyDelta(var=" << var << ", delta=" << delta << ") FUNCTION BEG");
    addVarValue(var, delta);
    LOG("game_state.cpp\tapplyDelta(var=" << var << ", delta=" << delta << ") ADDED");
}

void GameState::applyDeltas(VariableChanges changes){
    LOG("game_state.cpp\tapplyDeltas(changes) FUNCTION BEG");
    for (auto& [var, val] : changes.changes){
        addVarValue(var, val.rand);
        LOG("game_state.cpp\tapplyDeltas(changes) ADDED (" << var << " value=" << getVarValue(var) << ")");
    }
    this->updateVariables();
    LOG("game_state.cpp\tapplyDeltas(changes) VARIABLES UPDATED");
}

void GameState::setVarValue(std::string name, double value){
    if (name == "_R" || name == "_NR") currentSeed = value;
    if (builtin.find(name) != builtin.end()) builtin.at(name) = value;
    LOG("game_state.cpp\tsetVarValue(name=" << name << ", value=" << value << ") FUNCTION BEG");
    auto it = variables.find(name);
    if (it != variables.end()){
        auto* var = Defs::getVariable(name);
        it->second.value = var->constrain(value);
        LOG("game_state.cpp\tsetVarValue(name=" << name << ", value=" << value << " VALUE SET");
    }
    else
        LOG("game_state.cpp\tsetVarValue(name=" << name << ", value=" << value << ") " << name << " NOT FOUND");

    updateEntries();
    updateCurrentInsight();
}  

void GameState::addVarValue(std::string name, double value){
    LOG("game_state.cpp\taddVarValue(name=" << name << ", value=" << value << ") FUNCTION BEG");

    auto it = variables.find(name);
    if (it != variables.end()){
        setVarValue(name, it->second.value + value);
        return;
    }

    auto itB = builtin.find(name);
    if (itB != builtin.end()){
        setVarValue(name, itB->second + value);
        return;
    }

    LOG("game_state.cpp\taddVarValue(name=" << name << ", value=" << value << ") " << name << " NOT FOUND");
}

void GameState::updateEntries(){
    updateTerms();
    updateVariables();
    updateButtons();
    updateProcesses();
}

void GameState::updateVariables(){
    for (auto& [name, entry] : variables){
        Variable* var = Defs::getVariable(name);
        if (var != nullptr){
            if (!entry.isUnlocked() && var->getUnlockCondition().evaluate(*this)){
                LOG("game_state.cpp\tupdateVariables() " << name << " UNLOCKED");
                entry.unlock();
            }
        }
    }
}

void GameState::updateTerms(){
    for (auto& [name, entry] : terms){
        Term* term = Defs::getTermByPath(name);
        if (term == nullptr) continue;
        bool tobeunlocked = true;
        for(auto& dependency : term->getDependencies()){
            if (!isVariableUnlocked(dependency))
                tobeunlocked = false;
                break;
        }
        if (!tobeunlocked) continue;
        if (term->getUnlockCondition().evaluate(*this)) entry.unlock();
    }
}

void GameState::updateButtons(){
    for (auto& [name, entry] : buttons){
        std::cout << "\nupdateButtons processing button '" << name << "'\n";
        Button* btn = Defs::getButton(name);

        if (btn == nullptr) {
            std::cout << "  button pointer null for " << name << "\n";
            continue;
        }
        
        if (!entry.isUnlocked() && !btn->isLocked(*this)){
            std::cout << "  unlocking button " << name << "\n";
            entry.unlock();
        }
    }
}

void GameState::updateProcesses(){
    for (auto& [name, entry] : processes){
        std::cout << "\nupdateProcesses processing process '" << name << "'\n";
        Process* proc = Defs::getProcess(name);

        if (proc == nullptr) continue;

        std::cout << "proc not null\n";

        if (!entry.isUnlocked() && !proc->isLocked(*this)){
            std::cout << "unlocking process\n";
            entry.unlock();
        }

        if (!entry.isUnlocked()) return;

        std::cout << "checking for running\n";

        if (entry.isRunning()){
            std::cout << "checking for end\n";
            if (proc->isEndConditionMet(*this)){
                std::cout << "stopping\n";
                entry.stop();
            }
        }
        else{
            std::cout << "checking for start\n";
            if (proc->isStartConditionMet(*this) && !proc->isEndConditionMet(*this)){
                entry.start();
                addNewProcessEvent(proc, proc->getInterval(*this));
            }
        }
    }
}

bool GameState::isButtonTermUnlocked(std::string btn, std::string name){
    std::cout << "checking buttonterm\n";
    std::string path = "B:"+btn+"."+name;
    auto it = terms.find(path);
    if (it == terms.end()) return false;
    return it->second.isUnlocked();
}
bool GameState::isProcessTermUnlocked(std::string proc, std::string name){
    std::string path = "P:"+proc+"."+name;
    auto it = terms.find(path);
    if (it == terms.end()) return false;
    return it->second.isUnlocked();
}

bool GameState::isVariableUnlocked(std::string name) const{
    if (name == "_R" || name == "_NR" || builtin.find(name) != builtin.end())
        return true;
    if (variables.find(name) == variables.end()) return false;
    return variables.at(name).isUnlocked();
}

void GameState::blockVariable(std::string name){
    if (variables.find(name) != variables.end())
        variables.at(name).incrementBlockCounter();
}

void GameState::unblockVariable(std::string name){
    if (variables.find(name) != variables.end())
        variables.at(name).decrementBlockCounter();
}

bool GameState::isVariableBlocked(std::string name) const{
    if (variables.find(name) == variables.end()) return false;
    return variables.at(name).isBlocked();
}

int GameState::getVariableBlockCounter(std::string name){
    auto it = variables.find(name);
    if (it != variables.end()) return it->second.getBlockedCounter();
    return 0;
}

void GameState::addVariable(Variable* variable){
    if (variables.count(variable->getName())) return;
    VariableEntry entry(variable->getDefaultValue());
    std::string name = variable->getName();
    variables.insert({name, entry});
}

void GameState::addVariables(){
    LOG("why is ADDVARIABLES CALLED?? I SHOULD ONLY CALL IT AT THE START AND THEN ONLY UPDATE");
    for (auto& [name, var] : Defs::vars){
        addVariable(&var);
    }
    updateVariables();
}

VariableEntry::VariableEntry(double value){
    this->value = value;
    this->realValue = value;
    lock();
}

ButtonEntry::ButtonEntry(){
    lock();
}

void GameState::addButton(Button* button){
    ButtonEntry entry;
    for(auto& term : button->getTerms()){
        std::string path = "B:"+button->getName()+"."+term->getName();
        terms.insert_or_assign(path, TermEntry());
    }
    std::string name = button->getName();
    buttons.insert({name, entry});
}

void GameState::addButtons(){
    for(auto& [name, btn] : Defs::btns){
        addButton(&btn);
    }
    updateButtons();
}

void GameState::addProcess(Process* process){
    ProcessEntry entry;
    for(auto& term : process->getTerms()){
        std::string path = "B:"+process->getName()+"."+term->getName();
        terms.insert_or_assign(path, TermEntry());
    }
    std::string name = process->getName();
    processes.insert({name, entry});
}

void GameState::addProcesss(){
    for(auto& [name, proc] : Defs::procs){
        addProcess(&proc);
    }
    updateProcesses();
}

void GameState::addBuiltin(){

}

void GameState::init(){
    std::cout << "GameState::init() begin\n";
    std::cout << "  variables size before: " << variables.size() << "\n";
    addVariables();
    std::cout << "  after addVariables, vars size=" << variables.size() << "\n";
    addButtons();
    std::cout << "  after addButtons, buttons size=" << buttons.size() << " terms size=" << terms.size() << "\n";
    addProcesss();
    std::cout << "  after addProcesss, processes size=" << processes.size() << " terms size=" << terms.size() << "\n";
    addBuiltin();
    std::cout << "GameState::init() end\n";
}

bool GameState::isButtonUnlocked(std::string name) const{
    if (buttons.find(name) == buttons.end()) return false;
    return buttons.at(name).isUnlocked();
}

void GameState::printUnlocked(){
    for (auto& [name, entry] : variables){
        if (entry.isUnlocked())
            std::cout << "unlocked: " << name << std::endl;
    }
}

double GameState::getCurrentrandom() const{
    return currentSeed;
}

void GameState::step(){
    uint64_t multiplier = 6364136223846793005ULL;
    uint64_t increment = 1442695040888963407ULL;
    currentSeed = currentSeed*multiplier + increment;
}

double GameState::insertNewConditionResult(bool result){
    auto& vec = probabilities[currentTerm];
    if (vec.size() >= currentIndex){
        vec.resize(currentIndex+1);
    }
    return vec[currentIndex].update(result);
}

double GameState::getVarValue(std::string name){
    if (name == "_R"){
        if (forcedRandom != -1) return forcedRandom;
        return currentSeed/RANDOM_MAX;
    }
    if (name == "_NR"){
        step();
        if (forcedRandom != -1) return forcedRandom;
        return currentSeed/RANDOM_MAX;
    }
    if (this->builtin.find(name) != this->builtin.end()){
        return builtin.at(name);
    }
    if (this->variables.find(name) != this->variables.end()){
        return variables.at(name).value;
    }

    return 0;
}

void GameState::sendPacket(Packet packet, bool update = true) {
    // packets with lowest arrivalTime at the end
    auto it = packets.begin();

    while (it != packets.end()){
        if (it->arrivalTime <= packet.arrivalTime)
            break;
        it++;
    }

    LOG("game_state.cpp\taddPacket() variable=" << packet.variable);
    std::string name = packet.variable;
    for(auto lock : packet.expression.variableLocks){
        blockVariable(lock);
    }

    packets.insert(it, std::move(packet));

    if (update){
        updatePacketsAndRealValues();
    }
}

void GameState::sendPackets(std::vector<Packet>& packets) {
    for(auto& packet : packets){
        sendPacket(packet, false);
    }
    packets.clear();
    updatePacketsAndRealValues();
}

double GameState::getPacketsCount(std::string var){
    double cnt=0;
    for(auto& packet : packets){
        if (packet.variable == var) cnt++;
    }
    return cnt;
}

void GameState::addPacketFromAnExpression(const Expression& expression, std::vector<Packet>& packets, ButtonPosition startPos, SourceID source){
    addPacketFromAnExpression(expression, packets, startPos, inGameTime, seed, source);
}

void GameState::addPacketFromAnExpression(const Expression& expression, std::vector<Packet>& packets, ButtonPosition startPos, double time, uint64_t& seed, SourceID source){
    auto outputs = expression.expr->getOutputs(true);
    if (outputs.empty()) return;
    std::string name = *outputs.begin();

    std::unique_ptr<Node> exprNode = expression.expr->getPacketExpression(*this, true);
    

    LOG("packet.cpp\tgetPackets() NAME=" << name << " DELTA=" << "?");
    Variable* var = Defs::getVariable(name);

    Expression expr(std::move(exprNode), expression.variableLocks);

    Packet p(std::move(expr));
    p.variable = name;
    p.startPos = startPos;
    if (var->getHomeButton() == nullptr){
        LOG("packet.cpp\tgetPackets() NAME=" << p.variable << " HAVE AN INVALID HOME BUTTON");
    }
    p.endPos = var->getHomeButton()->getPosition();
    p.startTime = time;
    if (p.endPos.isSameAs(p.startPos)) p.duration = 0;
    else{
        p.duration = (getDistance(startPos, p.endPos)/PACKET_SPEED)*(getRandom(seed)/RANDOM_MAX + 0.5);
        LOG("packet.cpp\tgetPackets() DURATION=" << p.duration);
    }
    p.arrivalTime = p.startTime + p.duration;
    p.source = source;
    
    LOG("packet.cpp\tgetPackets() NAME=" << p.variable << " DELTA=" << "?" << " PACKET CREATED");

    auto it = packets.begin();

    while (it != packets.end()){
        if (it->arrivalTime <= p.arrivalTime)
            break;
        it++;
    }

    packets.insert(it, std::move(p));

    LOG("packet.cpp\tgetPackets() NAME= DELTA=" << "?" << " PACKET PUSHED");
}

std::vector<Packet> GameState::generatePackets(Button* button){
    return generatePackets(button, button->getPosition(), inGameTime, seed);
}

std::vector<Packet> GameState::generatePackets(Process* process, ButtonPosition startPos){
    return generatePackets(process, startPos, inGameTime, seed);
}

std::vector<Packet> GameState::generatePackets(Button* button, ButtonPosition startPos, double time, uint64_t& seed){
    if (button == nullptr) return {};
    LOG("packet.cpp\tgetPackets() FUNCTION BEG");
    std::vector<Packet> packets;
    int termID = 0; int exprID = 0;
    for(auto& term : button->getTerms()){
        if (term->getState(*this) != InsightableState::Unblocked) {
            termID++; continue;
        }
        for(auto& expression : term->getExpressions()){
            SourceID source = { SourceType::ProcessS, button->getName(), termID, exprID };
            addPacketFromAnExpression(expression, packets, startPos, time, seed, source);
            exprID++;
        }
        termID++; exprID = 0;
    }
    LOG("packet.cpp\tgetPackets() FUNCTION END");
    return packets;
}

std::vector<Packet> GameState::generatePackets(Process* process, ButtonPosition startPos, double time, uint64_t& seed){
    if (process == nullptr) return {};
    LOG("packet.cpp\tgetPackets() FUNCTION BEG");
    std::vector<Packet> packets;
    int termID = 0; int exprID = 0;
    for(auto& term : process->getTerms()){
        if (term->getState(*this) != InsightableState::Unblocked) {
            termID++; continue;
        }
        for(auto& expression : term->getExpressions()){
            SourceID source = { SourceType::ProcessS, process->getName(), termID, exprID };
            addPacketFromAnExpression(expression, packets, startPos, time, seed, source);
            exprID++;
        }
        termID++; exprID = 0;
    }
    LOG("packet.cpp\tgetPackets() FUNCTION END");
    return packets;
}

void GameState::addNewProcessEvent(Process* process, double seconds){
    if (process == nullptr) return;
    auto it = calendar.begin();

    auto time = getInGameTime()+seconds;

    while (it != calendar.end()){
        if (it->time <= time)
            break;
        it++;
    }

    LOG("game_state.cpp\taddNewProcessEvent() process=" << process->getName() << " time=" << inGameTime+seconds);
    CalendarEntry entry = { process, CalendarEntryType::ProcessTick, time };

    calendar.insert(it, entry);
}

double GameState::getRealValue(std::string name) const{
    //std::cout << "getting real value\n";
    auto it = variables.find(name);
    if (it != variables.end())
        return it->second.realValue;
    return 0;
}

void GameState::setRealValue(std::string name, double value){
    auto it = variables.find(name);
    if (it != variables.end()){
        it->second.realValue = value;
    }
}

void GameState::clearRealValues(){
    for(auto& [name, entry] : variables){
        entry.realValue = entry.value;
    }
}

void GameState::updatePacketsAndRealValues(){
    clearRealValues();
    auto it = packets.end();
    while(it != packets.begin()){
        it--;
        double newValue = it->expression.evaluate(*this, ValueType::Real);
        double oldValue = getRealValue(it->variable);
        setRealValue(it->variable, newValue);
        LOG("game_state.cpp\tupdatePacketsAndRealValues() new Real Value for " << it->variable << ": " << newValue << " (" << oldValue << ")");
        it->update(newValue-oldValue);
    }
    updateCurrentInsight();
}

void GameState::setCurrentInsight(std::vector<DisplayLine> insight) {
    LOG("game_state.hpp\tsetCurrentInsight() FUNCTION BEG");
    this->currentInsight = std::move(insight);
    LOG("game_state.hpp\tsetCurrentInsight() FUNCTION END");
};

void GameState::setCurrentInsightable(Insightable* insightable){
    LOG("game_state.hpp\tsetCurrentInsightable() FUNCTION BEG");
    if (insightable == nullptr){
        currentInsight.clear();
        return;
    }
    LOG("game_state.hpp\tsetCurrentInsightable() FUNCTION BEG");
    currentInsightable = insightable;
    LOG("game_state.hpp\tsetCurrentInsightable() CURRENT INSIGHTABLE UPDATED");
    auto insight = currentInsightable->insight(*this, 0);
    setCurrentInsight(insight);
    LOG("game_state.hpp\tsetCurrentInsightable() CURRENT INSIGHT UPDATED");
};

void GameState::updateCurrentInsight(){
    LOG("game_state.hpp\tupdateCurrentInsight() FUNCTION BEG");
    if (currentInsightable == nullptr){
        LOG("game_state.hpp\tupdateCurrentInsight() Insightable is null - clearing");
        currentInsight.clear();
        return;
    }
    auto in = currentInsightable->insight(*this, 0);
    LOG("game_state.hpp\tupdateCurrentInsight() Setting current Insight");
    setCurrentInsight(in);
    LOG("game_state.hpp\tupdateCurrentInsight() Current insight set");
}

bool GameState::isProcessUnlocked(std::string name) const{
    auto it = processes.find(name);
    if (it == processes.end()) return false;
    return it->second.isUnlocked();
}

bool GameState::isProcessActive(std::string name) const{
    auto it = processes.find(name);
    if (it == processes.end()) return false;
    return it->second.isRunning();
}

std::map<SourceID, VariableChanges> GameState::predict(Button* button) const{
    LOG("prediction start");
    GameState copy(*this);
    copy.currentInsightable = nullptr;
    auto packets = copy.generatePackets(button);
    double generatedPackets = packets.size();
    LOG("generated total of " << packets.size() << " predict packets");
    for(auto& packet : packets){
        packet.flag = true;
    }
    copy.sendPackets(packets);

    std::map<SourceID, VariableChanges> effects;
    
    while(generatedPackets > 0){
        double calTime = copy.calendar.empty() ? INFINITY : copy.calendar.back().time;
        double packTime = copy.packets.empty() ? INFINITY : copy.packets.back().arrivalTime;

        if (calTime < packTime){
            auto& entry = copy.calendar.back();

            auto packets = copy.generatePackets(entry.process, ButtonPosition(0, 5));
            copy.sendPackets(packets);
            copy.updateProcesses();
            if (copy.isProcessActive(entry.process->getName())){
                double interval = entry.process->getInterval(copy);
                copy.addNewProcessEvent(entry.process, interval);
            }
            copy.calendar.pop_back();
        }
        else {
            auto& entry = copy.packets.back();

            double newValue = entry.expression.evaluate(copy);
            if (entry.flag){
                double delta = newValue - copy.getVarValue(entry.variable);
                LOG("predict new delta of var " << entry.variable << " is " << delta);
                effects.insert_or_assign(entry.source, VariableChanges(entry.variable, delta));
                generatedPackets--;
            }
            for(auto lock : entry.expression.variableLocks){
                copy.unblockVariable(lock);
            }
            copy.setVarValue(entry.variable, newValue);
            LOG("predict " << entry.variable << " is now " << newValue);
            copy.packets.pop_back();
        }
    }

    LOG("predicting end");
    return effects;
}
