#include "utils.hpp"
#include "button.hpp"
#include "process.hpp"

#include <memory>
#include <filesystem>
#include "../libs/json/json.hpp"
#include <fstream>

using json = nlohmann::json;

std::string formatDouble(double val, bool includeSign){
    if (val == 0) return "0";
    std::string n = std::to_string(val);
    n.erase(n.find_last_not_of('0')+1, n.size()-1);
    if (n[n.size()-1] == '.') n.erase(n.size()-1);
    if (val >= 0 && includeSign) return "+" + n;
    return n;
}

std::unordered_map<std::string, Variable> Defs::vars;
std::unordered_map<std::string, Button>   Defs::btns;
std::unordered_map<std::string, Process>  Defs::procs;

void Defs::addVariable(Variable var){
    if (vars.find(var.getName()) != vars.end())
        Log::warnHigh("Multiple definitions of variable \"" + var.getName() + "\"");
    vars.insert_or_assign(var.getName(), std::move(var));
}

/// @brief Returns a pointer to a Variable with a given name.
/// @param name name of a Variable to be found
/// @return Pointer to a Variable, nullptr if not found. 
Variable* Defs::getVariable(std::string name){
    if (vars.find(name) == vars.end()) return nullptr;
    return &(vars.at(name));
}

void Defs::addButton(Button btn){
    if (btns.find(btn.getName()) != btns.end())
        Log::warnHigh("Multiple definitions of button \"" + btn.getName() + "\"");
    btns.insert_or_assign(btn.getName(), std::move(btn));
}

// returns a pointer to a button with given name or a nullptr if not found
Button* Defs::getButton(std::string name){
    auto it = btns.find(name);
    if (it == btns.end()) return nullptr;
    return &(it->second);
}

void Defs::addProcess(Process proc){
    if (procs.find(proc.getName()) != procs.end())
        Log::warnHigh("Multiple definitions of process \"" + proc.getName() + "\"");
    procs.insert_or_assign(proc.getName(), std::move(proc));
}

Process* Defs::getProcess(std::string name){
    auto it = procs.find(name);
    if (it == procs.end()) return nullptr;
    return &(it->second);
}


void Defs::loadButtons(std::string path){
    for (const auto& entry : std::filesystem::directory_iterator(path)){
        Log::setContext(entry.path().string());
        LOG("button loading, new entry");
        if (!entry.is_regular_file()) continue;

        LOG("button loading, regular file");

        std::ifstream file(entry.path());

        if (!file.is_open()){
            Log::warn("Failed to open");
            continue;
        }

        json j = json::parse(file);

        LOG("button loading, parsed");

        if (!j.contains("name")){
            Log::error("Missing required field \"name\"");
        }

        if (!j.contains("position")){
            Log::error("Missing required field \"position\"");
        }

        LOG("button loading, name & positions");

        std::string name = j["name"];

        Button button(name);

        LOG("button loading, empty button object");

        if (j.contains("displayStates")){
            auto& displayStates = j["displayStates"];
            for(const auto& state : displayStates){
                if (!state.contains("text"))
                    Log::error("Missing required field \"displayStates.text\"");
                if (!state.contains("condition"))
                    Log::warn("Missing field \"displayStates.condition\", defaulting to \"1\"");
                Expression condition = construct(tokenize(state.value("condition", "1")));
                condition.normalize();
                button.setDisplay(std::move(condition.expr), state["text"]);
            }
        }
        else{
            Log::warn("Missing field \"displayStates\"");
        }

        std::cout << "button loading, displayStates\n";

        auto& jp = j["position"];
        button.setPosition(jp.value("row", 0), jp.value("col", 0));

        LOG("button loading, positios");

        if (j.contains("terms")){
            auto& terms = j["terms"];
            for(const auto& t : terms){
                if (!t.contains("name")) 
                    Log::error("Missing required field \"terms.name\"");
                if (!t.contains("expressions"))
                    Log::error("Missing required field \"terms[" + t["name"].dump() + "].expressions\"");
                std::string name = t.value("name", "unknown_term");
                LOG(name);
                Term term(name);

                LOG("loaded name");

                if (!t.contains("condition"))
                    Log::warn("Missing field \"terms[" + t["name"].dump() + "].condition\" of term, defaulting to \"1\"");
                Expression condition = construct(tokenize(t.value("condition", "1")));
                if (condition.expr->isConstantValue(0))
                    Log::warn("Field \"terms[\"" + t["name"].dump() + "\"].condition is always false");
                condition.normalize();
                term.setCondition(std::move(condition.expr));

                LOG("loaded condition");

                if (!t.contains("unlockCondition"))
                    Log::warn("Missing field \"terms[" + t["name"].dump() + "].unlockCondition\" of term, defaulting to \"1\"");
                Expression unlockCondition = construct(tokenize(t.value("unlockCondition", "1")));
                if (unlockCondition.expr->isConstantValue(0))
                    Log::warn("Field \"terms[\"" + t["name"].dump() + "\"].unlockCondition is always false");
                unlockCondition.normalize();
                {
                    std::unique_ptr<Node> temp = std::move(unlockCondition.expr);
                    term.setUnlockCondition(std::move(temp));
                }

                LOG("loaded unlockCondition");

                for(const auto& expr : t["expressions"]){
                    Expression expression = construct(tokenize(expr));
                    term.addExpression(std::move(expression));
                }
                if (t["expressions"].size() == 0)
                    Log::warnHigh("Unspecified field \"terms[" + t["name"].dump() + "].expressions\"");
                LOG("before adding new term\n");
                button.addTerm(std::make_unique<Term>(std::move(term)));
            }
        }
        else
            Log::warnHigh("Missing field \"terms\"");

        LOG("button loading, terms");

        Defs::addButton(std::move(button));

        Log::info("Succesfully loaded");
    }
}

Polarity stringToPolarity(std::string polarity){
    if (polarity == "normal") return Polarity::Normal;
    if (polarity == "inverted") return Polarity::Inverted;
    if (polarity == "absolute") return Polarity::Absolute;
    if (polarity == "neutral") return Polarity::Neutral;
    Log::warnHigh("Invalid value for \"polarity\": " + polarity + ", defaulting to \"neutral\", expected \"absolute\", \"inverted\", \"neutral\" or \"normal\"");
    return Polarity::Neutral;
}

void Defs::loadVariables(std::string path, std::unordered_map<std::string, std::string>& linkerMap){
    for (const auto& entry : std::filesystem::directory_iterator(path)){
        Log::setContext(entry.path().string());
        if (!entry.is_regular_file()) continue;

        std::ifstream file(entry.path());

        if (!file.is_open()){
            Log::warn("Failed to open");
            continue;
        }

        json j = json::parse(file);

        if (!j.contains("name")){
            Log::error("Missing required field \"name\"");
        }

        std::string name = j["name"];

        VariableType type = VariableType::Double;

        if (j.contains("type")){
            if (j["type"] == "B")
                type = VariableType::Boolean;
            else if (j["type"] == "D")
                type = VariableType::Double;
            else if (j["type"] == "I")
                type = VariableType::Int;
            else if (j["type"] == "E"){
                type = VariableType::Enum;
                if (!j.contains("states"))
                    Log::error("Missing required field \"type.states\" (required for \"Enum\" type variables)");
                if (j["states"].empty())
                    Log::error("Unspecified field \"type.states\"  (required for \"Enum\" type variables)");
            }
            else if (j["type"] == "P")
                type = VariableType::Percentage;
            else
                Log::error("Invalid value for field \"type\": " + j["type"].dump() + ", expected \"B\", \"D\", \"E\", \"I\" or \"P\"");
        }
        else{
            Log::warn("Missing field \"type\", defaulting to \"Double\"");
        }

        ScoreParams scoreParams = {100, 0, Polarity::Neutral};;
        if (j.contains("scoreParams")){
            auto& js = j["scoreParams"];
            if (!js.contains("knee"))
                Log::warn("Missing field \"knee\", defaulting to 100");
            scoreParams.knee = js.value("knee", 100);
            if (!js.contains("offset"))
                Log::warn("Missing field \"offset\", defaulting to 0");
            scoreParams.offset = js.value("offset", 0);
            if (!js.contains("polarity"))
                Log::warn("Missing field \"polarity\", defaulting to \"neutral\"");
            scoreParams.polarity = stringToPolarity(js.value("polarity", "neutral"));
        }
        else
            Log::warn("Missing field \"scoreParams\", defaulting to \"knee\"=100, \"offset\"=0, \"polarity\"=\"neutral\"");

        if (j.contains("homeButton")){
            linkerMap[name] = j["homeButton"];
        }
        else
            Log::error("Missing required field \"homeButton\"");

        Expression condition = construct(tokenize(j.value("unlockCondition", "1")));
        condition.normalize();
        Variable var(
            name, 
            scoreParams, 
            std::move(condition.expr), 
            j.value("defaultValue", 0.0),
            type
        );

        if (j.contains("granularity")){
            var.setGranularity(j["granularity"]);
        }
        else
            Log::warn("Missing field \"granularity\", defaulting to 1");

        if (var.getType() == VariableType::Enum){
            for(auto state : j["states"]){
                if (var.doesStateExist(state))
                    Log::warnHigh("State \"" + state.dump() + "\" already exists");
                var.addState(state);
            }
        }

        Defs::addVariable(std::move(var));

        Log::info("Succesfully loaded");
    }
}

void Defs::loadProcesses(std::string path){
    for (const auto& entry : std::filesystem::directory_iterator(path)){
        Log::setContext(entry.path().string());
        if (!entry.is_regular_file()) continue;

        std::ifstream file(entry.path());

        if (!file.is_open()){
            Log::warn("Failed to open");
            continue;
        }

        json j = json::parse(file);

        if (!j.contains("name")){
            Log::error("Missing required field \"name\"");
        }

        std::string name = j["name"];

        Process process(name);

        if (j.contains("startCondition")){
            auto& cond = j["startCondition"];
            Expression condition = construct(tokenize(cond));
            condition.normalize();
            if (condition.expr->isConstantValue(0))
                Log::warnHigh("Field \"startCondition\" is always false");
            process.setStartCondition(std::move(condition.expr));
        }
        else{
            Log::error("Missing required field \"startCondition\"");
        }

        if (j.contains("endCondition")){
            auto& cond = j["endCondition"];
            Expression condition = construct(tokenize(cond));
            condition.normalize();
            if (condition.expr->isConstant() && !condition.expr->isConstantValue(0))
                Log::warnHigh("Field \"endCondition\" is always true");
            process.setEndCondition(std::move(condition.expr));
        }
        else{
            std::string cond = "!(" + j["startCondition"].dump() + ")";
            Expression condition = construct(tokenize(cond));
            condition.normalize();
            if (condition.expr->isConstant() && !condition.expr->isConstantValue(0))
                Log::warnHigh("Field \"endCondition\" is always true");
            process.setEndCondition(std::move(condition.expr));
            Log::warn("Missing field \"endCondition\", defaulting to !(startCondition)");
        }

        if (j.contains("interval")){
            auto& inter = j["interval"];
            Expression interval = construct(tokenize(inter));
            process.setInterval(std::move(interval.expr));
        }
        else
            Log::error("Missing required field \"interval\"");

        if (j.contains("terms")){
            auto& terms = j["terms"];
            for(const auto& t : terms){
                if (!t.contains("name")) 
                    Log::error("Missing required field \"terms.name\"");
                if (!t.contains("expressions"))
                    Log::error("Missing required field \"terms.expressions\"");
                Term term(t["name"]);
                if (!t.contains("condition"))
                    Log::warn("Missing field \"terms.condition\", defaulting to \"1\"");
                Expression condition = construct(tokenize(t.value("condition", "1")));
                condition.normalize();
                term.setCondition(std::move(condition.expr));

                if (!t.contains("unlockCondition"))
                    Log::warn("Missing field \"terms[" + t["name"].dump() + "].unlockCondition\" of term, defaulting to \"1\"");
                Expression unlockCondition = construct(tokenize(t.value("unlockCondition", "1")));
                if (unlockCondition.expr->isConstantValue(0))
                    Log::warn("Field \"terms[\"" + t["name"].dump() + "\"].unlockCondition is always false");
                unlockCondition.normalize();
                {
                    std::unique_ptr<Node> temp = std::move(unlockCondition.expr);
                    term.setUnlockCondition(std::move(temp));
                }

                for(const auto& expr : t["expressions"]){
                    Expression expression = construct(tokenize(expr));
                    term.addExpression(std::move(expression)); // problem
                }
                if (t["expressions"].size() == 0)
                    Log::warnHigh("Unspecified field \"terms.expressions\"");
                process.addTerm(std::make_unique<Term>(std::move(term)));
            }
        }
        else
            Log::warnHigh("Missing field \"terms\"");

        Defs::addProcess(std::move(process));

        Log::info("Succesfully loaded");
    }
}

void Defs::linkVariableHomeButtons(std::unordered_map<std::string, std::string>& linkerMap){
    Log::setContext("linking");
    LOG("utils.cpp\tlinkVariableHomeButtons() FUNCTION BEG.");
    for(auto [varName, btnName] : linkerMap){
        Button* btn = getButton(btnName);
        if (btn != nullptr){
            LOG("utils.cpp\tlinkVariableHomeButtons() " << varName << "linked to (" << btnName << ").");
            Variable* var = getVariable(varName);
            if (var == nullptr)
                Log::error("Variable " + varName + " undefined");
            var->setHomeButton(*btn);
        }
        else Log::error("Button " + btnName + " undefined");
    }
    Log::info("Succesfully linked");
}

void Defs::bind(){
    Log::setContext("binding");
    for(auto& [varName, var] : vars){
        var.bind();
    }
    Log::info("Succesfully binded variables");
    for(auto& [btnName, btn] : btns){
        btn.bind();
    }
    Log::info("Succesfully binded buttons");
    for(auto& [procName, proc] : procs){
        proc.bind();
    }
    Log::info("Succesfully binded processes");

    for(auto& [btnName, btn] : btns){
        btn.updateTermsSets();
    }
    Log::info("Succesfully updated buttons term sets");
    
    for(auto& [procName, proc] : procs){
        proc.updateTermsSets();
    }
    Log::info("Succesfully updated processes term sets");

    Log::info("Succesfully binded");
}

Term* Defs::getTermByPath(std::string path){
    size_t colonPos = path.find(':');
    if (colonPos == std::string::npos)
        return nullptr;

    char prefix = path[0];
    path = path.substr(colonPos + 1);

    size_t dotPos = path.find('.');
    if (dotPos == std::string::npos)
        return nullptr;

    std::string parentName = path.substr(0, dotPos);
    std::string childName = path.substr(dotPos + 1);

    Insightable* parent = nullptr;
    if (prefix == 'P') parent = getProcess(parentName);
    else if (prefix == 'B') parent = getButton(parentName);
    else return nullptr;

    if (!parent) return nullptr;

    return parent->getTerm(childName);
}

Insightable* Defs::getTarget(std::string targetPath){
    size_t colonPos = targetPath.find(':');
    if (colonPos == std::string::npos)
        Log::error("Target " + targetPath + ", is missing \":\"");

    char prefix = targetPath[0];
    targetPath = targetPath.substr(colonPos + 1);

    size_t dotPos = targetPath.find('.');
    std::string parentName = targetPath.substr(0, dotPos);
    std::string childName = (dotPos != std::string::npos) ? targetPath.substr(dotPos + 1) : "";

    Insightable* parent = nullptr;
    if (prefix == 'P') parent = getProcess (parentName);
    else if (prefix == 'B') parent = getButton  (parentName);
    else if (prefix == 'V') parent = getVariable(parentName);
    else Log::error("Invalid prefix " + std::to_string(prefix) + ", expected \"P\", \"B\" or \"V\"");
    if (!parent) return nullptr;

    if (!childName.empty()){
        return parent->getTerm(childName);
    }
    return parent;
}

double getDistance(ButtonPosition start, ButtonPosition end){
    return sqrt(pow(start.row - end.row, 2) + pow(start.col - end.col, 2));
}
