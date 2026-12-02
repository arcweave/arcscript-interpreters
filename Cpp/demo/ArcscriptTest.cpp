// ArcscriptTranspilerTest.cpp: This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <any>
#include <vector>
#include <nlohmann/json.hpp>
#include "ArcscriptTranspiler.h"

#ifdef _WIN64
#define strdup _strdup
#endif

using json = nlohmann::json;

using namespace Arcweave;

UVariable* getInitialVars(json initialVarsJson) {
    auto initVars = new UVariable[initialVarsJson.size()];
    int i = 0;
    for (json::iterator it = initialVarsJson.begin(); it != initialVarsJson.end(); ++it) {
        std::string id = it.value()["id"].get<std::string>();
        std::string name = it.value()["name"].get<std::string>();
        std::string type = it.value()["type"].get<std::string>();

        initVars[i].id = strdup(id.c_str());
        initVars[i].name = strdup(name.c_str());
        initVars[i].has_default_value = true;
        if (it.value().contains("scope")) {
            initVars[i].scope = strdup(it.value()["scope"].get<std::string>().c_str());
        }
        initVars[i].type = VariableType::AW_ANY;
        if (type == "string") {
            initVars[i].type = VariableType::AW_STRING;
        }
        else if (type == "integer") {
            initVars[i].type = VariableType::AW_INTEGER;
        }
        else if (type == "double") {
            initVars[i].type = VariableType::AW_DOUBLE;
        }
        else if (type == "boolean") {
            initVars[i].type = VariableType::AW_BOOLEAN;
        }

        // The fixtures in Cpp/demo/tests set only "value", which is also the
        // default; the shared fixtures in tests/ set only "defaultValue", which
        // is also the initial value, as in the TypeScript and C# fixtures.
        const json value = it.value().contains("value") ? it.value()["value"] : it.value().value("defaultValue", json());
        const json defaultValue = it.value().contains("defaultValue") ? it.value()["defaultValue"] : value;

        if (initVars[i].type == VariableType::AW_STRING) {
            initVars[i].string_val = strdup(value.get<std::string>().c_str());
            initVars[i].default_string_val = strdup(defaultValue.get<std::string>().c_str());
        }
        else if (initVars[i].type == VariableType::AW_INTEGER) {
            initVars[i].int_val = value.get<int>();
            initVars[i].default_int_val = defaultValue.get<int>();
        }
        else if (initVars[i].type == VariableType::AW_DOUBLE) {
            initVars[i].double_val= value.get<double>();
            initVars[i].default_double_val = defaultValue.get<double>();
        }
        else if (initVars[i].type == VariableType::AW_BOOLEAN) {
            initVars[i].bool_val = value.get<bool>();
            initVars[i].default_bool_val = defaultValue.get<bool>();
        }
        i += 1;
    }

    return initVars;
}

void freeInitialVars(UVariable* initVars, size_t initVarLen) {
    for (size_t i = 0; i < initVarLen; i++) {
        free(const_cast<char *>(initVars[i].id));
        free(const_cast<char *>(initVars[i].name));
        free(const_cast<char *>(initVars[i].scope));
        if (initVars[i].type == VariableType::AW_STRING) {
            free(const_cast<char *>(initVars[i].string_val));
            free(const_cast<char *>(initVars[i].default_string_val));
        }
    }
    delete[] initVars;
}

std::map<std::string, std::any> getExpectedChanges(json changes) {
    std::map<std::string, std::any> expectedChanges;

    for (json::iterator it = changes.begin(); it != changes.end(); ++it) {
        const std::string& varId = it.key();
        const json& value = it.value();

        if (value.type() == json::value_t::string) {
            expectedChanges[varId] = value.get<std::string>();
        }
        else if (value.type() == json::value_t::number_float || value.type() == json::value_t::number_integer) {
            expectedChanges[varId] = value.get<float>();
        }
        else if (value.type() == json::value_t::boolean) {
            expectedChanges[varId] = value.get<bool>();
        }
    }
    return expectedChanges;
}

UVisit* getVisits(json initVisits) {
    if (initVisits.empty()) return nullptr;
    auto visits = new UVisit[initVisits.size()];
    int i = 0;
    for (json::iterator it = initVisits.begin(); it != initVisits.end(); ++it) {
        visits[i].elId = strdup(it.key().c_str());
        visits[i].visits = it.value().get<int>();
        i += 1;
    }
    return visits;
}

void freeVisits(UVisit* visits, size_t visitsLen) {
    for (size_t i = 0; i < visitsLen; i++) {
        free(const_cast<char *>(visits[i].elId));
    }
    delete[] visits;
}

std::vector<std::string> events;

void onEvent(const char* eventName) {
    events.emplace_back(eventName);
}

void resetEvents() {
    events.clear();
}

std::string test(json testCase, size_t caseIndex, UVariable* initVars, size_t initVarLen) {
    std::stringstream errorOutput;

    const char* code = strdup(testCase["code"].get<std::string>().c_str());
    UVisit* visits = nullptr;
    size_t visitsLen = 0;
    const char* currentElement = nullptr;
    if (testCase.contains("elementId")) {
        currentElement = strdup(testCase["elementId"].get<std::string>().c_str());
    }
    else {
        currentElement = strdup("TestElement");
    }
    if (testCase.contains("visits")) {
        visits = getVisits(testCase["visits"]);
        visitsLen = testCase["visits"].size();
    }

    resetEvents();

    bool hasError = false;
    std::string errorType;
    if (testCase.contains("error")) {
        hasError = true;
        errorType = testCase["error"].get<std::string>();
    }
    UTranspilerOutput* result = nullptr;
    try {
        result = runScriptExport(code, currentElement, initVars, initVarLen, visits, visitsLen, onEvent);
    } catch (RuntimeErrorException &e) {
        if (!hasError) {
            errorOutput << "Unexpected Runtime Error: " << e.what() << std::endl;
        } else {
            if (errorType != "runtime") {
                errorOutput << "Received Runtime Error: " << e.what() << std::endl;
            }
        }
    } catch (ParseErrorException &e) {
        if (!hasError) {
            errorOutput << "Unexpected Parse Error: " << e.what() << std::endl;
        } else {
            if (errorType != "parse") {
                errorOutput << "Received Parse Error: " << e.what() << std::endl;
            }
        }
    }

    free(const_cast<char *>(currentElement));
    if (visits != nullptr) {
        freeVisits(visits, visitsLen);
    }


    if (result == nullptr) {
        if (!errorOutput.str().empty()) {
            std::stringstream temp;
            temp << "Test case " << caseIndex << " failed: \"" << code << "\"" << std::endl << errorOutput.rdbuf();
            errorOutput.swap(temp);
        }
        free(const_cast<char *>(code));
        return errorOutput.str();
    }

    if (hasError) {
        errorOutput << "Test case " << caseIndex << " failed: \"" << code << "\"" << std::endl;
        errorOutput << "Expected error of type: " << errorType << " but no error thrown." << std::endl;
        deallocateOutput(result);
        free(const_cast<char *>(code));
        return errorOutput.str();
    }

    const std::string expectedOutput = testCase.value("output", "");
    if (expectedOutput != result->output) {
        errorOutput << "Different Text Output" << std::endl;
        errorOutput << "EXPECTED:\t\"" << expectedOutput << "\"" << std::endl << "ACTUAL:\t\t\"" << result->output << "\"" << std::endl;
    }

    if (testCase.contains("changes")) {
        const json& expectedChanges = testCase["changes"];
        if (result->changesLen != expectedChanges.size()) {
            errorOutput << "Variable change count mismatch: expected " << expectedChanges.size()
                        << ", got " << result->changesLen << std::endl;
        }

        for (json::const_iterator it = expectedChanges.begin(); it != expectedChanges.end(); ++it) {
            const std::string& expectedChangeKey = it.key();
            const json& expectedChangeValue = it.value();
            UVariableChange change;
            bool found = false;
            for (int i = 0; i < result->changesLen; i++) {
                if (result->changes[i].varId == expectedChangeKey) {
                    change = result->changes[i];
                    found = true;
                    break;
                }
            }
            if (!found) {
                errorOutput << "Variable change not found: " << expectedChangeKey << ": " << expectedChangeValue << std::endl;
                continue;
            }

            if (change.type == VariableType::AW_STRING) {
                std::string expectedValue = expectedChangeValue.get<std::string>();
                if (expectedValue != change.string_result) {
                    errorOutput << "Variable change mismatch for " << expectedChangeKey << ": expected \"" << expectedValue << "\", got \"" << change.string_result << "\"" << std::endl;
                }
            } else if (change.type == VariableType::AW_INTEGER) {
                int expectedValue = expectedChangeValue.get<int>();
                if (expectedValue != change.int_result) {
                    errorOutput << "Variable change mismatch for " << expectedChangeKey << ": expected " << expectedValue << ", got " << change.int_result << std::endl;
                }
            } else if (change.type == VariableType::AW_DOUBLE) {
                double expectedValue = expectedChangeValue.get<double>();
                if (expectedValue != change.double_result) {
                    errorOutput << "Variable change mismatch for " << expectedChangeKey << ": expected " << expectedValue << ", got " << change.double_result << std::endl;
                }
            } else if (change.type == VariableType::AW_BOOLEAN) {
                bool expectedValue = expectedChangeValue.get<bool>();
                if (expectedValue != change.bool_result) {
                    errorOutput << "Variable change mismatch for " << expectedChangeKey << ": expected " << expectedValue << ", got " << change.bool_result << std::endl;
                }
            }
        }
    }

    if (testCase.contains("events")) {
        std::vector<std::string> expectedEvents;
        for (auto event_json: testCase["events"]) {
            expectedEvents.push_back(event_json["name"].get<std::string>());
        }

        if (expectedEvents.size() != events.size()) {
            errorOutput << "Event count mismatch: expected " << expectedEvents.size() << ", got " << events.size() << std::endl;
        } else {
            for (size_t i = 0; i < expectedEvents.size(); i++) {
                if (expectedEvents[i] != events[i]) {
                    errorOutput << "Event mismatch at index " << i << ": expected \"" << expectedEvents[i] << "\", got \"" << events[i] << "\"" << std::endl;
                }
            }
        }
    }

    if (testCase.contains("result")) {
        bool expectedResult = testCase["result"].get<bool>();
        if (result->conditionResult != expectedResult) {
            errorOutput << "Condition result mismatch: expected " << expectedResult << ", got " << result->conditionResult << std::endl;
        }
    }

    deallocateOutput(result);

    if (!errorOutput.str().empty()) {
        std::stringstream temp;
        temp << "Test case " << caseIndex << " failed: \"" << code << "\"" << std::endl << errorOutput.rdbuf();
        errorOutput.swap(temp);
    }

    free(const_cast<char *>(code));

    return errorOutput.str();
}

int testFile(const std::filesystem::path& path, int testIndex = -1) {
    std::ifstream f(path);
    if (!f.is_open()) {
        std::cerr << "Fixture file not found: " << path << std::endl;
        return 1;
    }

    json data = json::parse(f);

    std::cout << "Testing file: " << path;

    json initVarsJson = data["initialVars"];
    UVariable* initVars = getInitialVars(initVarsJson);
    size_t initVarLen = initVarsJson.size();
    size_t caseIndex = 0;

    if (testIndex >= 0) {
        std::string errorOutput = test(data["cases"][testIndex], testIndex, initVars, initVarLen);

        if (!errorOutput.empty()) {
            std::cout << errorOutput << std::endl;
            freeInitialVars(initVars, initVarLen);
            return 1;
        }

        freeInitialVars(initVars, initVarLen);
        return 0;
    }

    bool fileError = false;
    for (const auto& testCase : data["cases"]) {

        std::string errorOutput = test(testCase, caseIndex, initVars, initVarLen);

        if (!errorOutput.empty()) {
            fileError = true;
            std::cout << std::endl << errorOutput;
        }
        caseIndex += 1;
    }

    if (!fileError) {
        std::cout << "\t\t\tSuccess" << std::endl;
    } else {
        std::cout << std::endl;
    }



    freeInitialVars(initVars, initVarLen);

    if (fileError) {
        return 1;
    }

    return 0;
}

int testResetAcrossInvocations(const char* resetScript) {
    UVariable variable;
    variable.id = "score-id";
    variable.name = "score";
    variable.type = VariableType::AW_INTEGER;
    variable.int_val = 10;
    variable.default_int_val = 10;
    variable.has_default_value = true;

    UTranspilerOutput* assignment = runScriptExport(
        "<pre><code>score = 25</code></pre>",
        "TestElement",
        &variable,
        1,
        nullptr,
        0,
        onEvent
    );
    variable.int_val = assignment->changes[0].int_result;
    deallocateOutput(assignment);

    UTranspilerOutput* reset = runScriptExport(
        resetScript,
        "TestElement",
        &variable,
        1,
        nullptr,
        0,
        onEvent
    );
    const bool passed = reset->changesLen == 1 &&
        reset->changes[0].type == VariableType::AW_INTEGER &&
        reset->changes[0].int_result == 10;
    deallocateOutput(reset);

    if (!passed) {
        std::cout << "Two-invocation reset failed for script: " << resetScript << std::endl;
        return 1;
    }
    return 0;
}

int testMissingDefaultRejected() {
    UVariable variable;
    variable.id = "score-id";
    variable.name = "score";
    variable.type = VariableType::AW_INTEGER;
    variable.int_val = 10;

    try {
        UTranspilerOutput* result = runScriptExport(
            "<pre><code>show(score)</code></pre>",
            "TestElement",
            &variable,
            1,
            nullptr,
            0,
            onEvent
        );
        deallocateOutput(result);
    } catch (RuntimeErrorException &e) {
        return std::string(e.what()) == "Variable score-id is missing a default value." ? 0 : 1;
    }

    return 1;
}

int testNullStringDefaultRejected() {
    UVariable variable;
    variable.id = "name-id";
    variable.name = "name";
    variable.type = VariableType::AW_STRING;
    variable.string_val = "current";
    variable.has_default_value = true;

    try {
        UTranspilerOutput* result = runScriptExport(
            "<pre><code>show(name)</code></pre>",
            "TestElement",
            &variable,
            1,
            nullptr,
            0,
            onEvent
        );
        deallocateOutput(result);
    } catch (RuntimeErrorException &e) {
        return std::string(e.what()) ==
            "String variable name-id must have current and default values." ? 0 : 1;
    }

    return 1;
}

int testNativeMissingCurrentRejected() {
    Variable variable;
    variable.id = "score-id";
    variable.name = "score";
    variable.type = VariableType::AW_INTEGER;
    variable.defaultValue = 10;

    try {
        ArcscriptTranspiler transpiler(
            "TestElement",
            {{ variable.id, variable }},
            {},
            onEvent
        );
    } catch (RuntimeErrorException &e) {
        return std::string(e.what()) == "Variable score-id is missing a current value." ? 0 : 1;
    }

    return 1;
}

int testNativeMissingDefaultRejected() {
    Variable variable;
    variable.id = "score-id";
    variable.name = "score";
    variable.type = VariableType::AW_INTEGER;
    variable.value = 10;

    try {
        ArcscriptTranspiler transpiler(
            "TestElement",
            {{ variable.id, variable }},
            {},
            onEvent
        );
    } catch (RuntimeErrorException &e) {
        return std::string(e.what()) == "Variable score-id is missing a default value." ? 0 : 1;
    }

    return 1;
}

int testLegacyAggregatePreservesScopeAndRejectsMissingDefault() {
    Variable variable{"score-id", "score", VariableType::AW_INTEGER, 10, "board"};
    if (variable.scope != "board") {
        return 1;
    }

    try {
        ArcscriptTranspiler transpiler(
            "TestElement",
            {{ variable.id, variable }},
            {},
            onEvent
        );
    } catch (RuntimeErrorException &e) {
        return std::string(e.what()) == "Variable score-id is missing a default value." ? 0 : 1;
    }

    return 1;
}



int testNativeApi() {
    bool hasErrors = false;
    hasErrors = testResetAcrossInvocations("<pre><code>reset(score)</code></pre>") != 0 || hasErrors;
    hasErrors = testResetAcrossInvocations("<pre><code>resetAll()</code></pre>") != 0 || hasErrors;
    hasErrors = testMissingDefaultRejected() != 0 || hasErrors;
    hasErrors = testNullStringDefaultRejected() != 0 || hasErrors;
    hasErrors = testNativeMissingCurrentRejected() != 0 || hasErrors;
    hasErrors = testNativeMissingDefaultRejected() != 0 || hasErrors;
    hasErrors = testLegacyAggregatePreservesScopeAndRejectsMissingDefault() != 0 || hasErrors;
    return hasErrors ? 1 : 0;
}

int main(int argc, char* argv[]) {
    if (argc == 3 && std::string(argv[1]) == "--fixture") {
        return testFile(argv[2]);
    }
    if (argc == 2 && std::string(argv[1]) == "--native") {
        return testNativeApi();
    }
    if (argc != 1) {
        std::cerr << "Usage: ArcscriptTest [--fixture <path> | --native]" << std::endl;
        return 1;
    }

    const std::vector<std::filesystem::path> testPaths = {
        "./tests/valid.json",
        "./tests/member.json",
        "./tests/conditions.json",
        "./tests/stringConcat.json",
        "./tests/runtimeErrors.json",
        "./tests/parseErrors.json",
    };
    bool hasErrors = false;
    for (const auto& path : testPaths) {
        if (!std::filesystem::exists(path)) {
            std::cerr << "Fixture file not found: " << path << std::endl;
            hasErrors = true;
            continue;
        }
        hasErrors = testFile(path) != 0 || hasErrors;
    }
    hasErrors = testNativeApi() != 0 || hasErrors;
    return hasErrors ? 1 : 0;
}
