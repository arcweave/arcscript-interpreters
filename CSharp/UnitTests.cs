#nullable enable
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using NUnit.Framework;
using Newtonsoft.Json;
using Arcweave.Interpreter;
using Arcweave.Interpreter.INodes;
using Arcweave.Project;

namespace Arcweave
{
public class Tests
{

    private static Project.Project CreateProject(TestFile testFile, TestCase testCase)
    {
        var variables = new Dictionary<string, Variable>();
        var boards = new Dictionary<string, Board>();
        var components = new Dictionary<string, Component>();
        foreach (var variable in testFile.initialVars.Values)
        {
            Variable v;
            if (variable.defaultValue is long l)
            {
                v = new Variable(variable.id, variable.name, (int)l);
            }
            else
            {
                v = new Variable(variable.id, variable.name, variable.defaultValue);
            }

            if (variable.cType == null || variable.cType == "global")
            {
                variables[variable.id] = v;
            }
            else if (variable.cType == "boards")
            {
                if (!boards.ContainsKey(variable.scope))
                {
                    boards[variable.scope] = new Board(variable.scope, new List<INode>(), variable.scope);
                }
                boards[variable.scope].AddVariable(v);
            }
            else if (variable.cType == "components")
            {
                if (!components.ContainsKey(variable.scope))
                {
                    components[variable.scope] = new Component(variable.scope);
                }
                components[variable.scope].AddVariable(v);
            }
        }
        
        if (testCase.values != null)
        {
            foreach (var scopeKvp in testCase.values)
            {
                foreach (var varDef in scopeKvp.Value)
                {
                    var varId = varDef.Key;
                    var varValue = varDef.Value;
                    if (scopeKvp.Key == "global")
                    {
                        variables[varId].Value = varValue;
                    }
                    else
                    {
                        throw new NotImplementedException("Only global scope variable updates is supported in CreateProject");
                    }
                }
            }
        }
        
        var nodes = new List<INode>();
        
        if (testCase.visits != null)
        {
            foreach (var kvp in testCase.visits)
            {
                var element = new Element(kvp.Key)
                {
                    Visits = kvp.Value
                };
                nodes.Add(element);
            }
        }
        var board = new Board("testBoardId", nodes);
        boards["testBoardId"] = board;

        var project = new Project.Project(
            boards.Values.ToList(),
            variables.Values.ToList(),
            components.Values.ToList()
        );

        return project;
    }

    private static IEnumerable<TestCaseData> GetValidTestData()
    {
        var tests = LoadJson("../../../__tests__/valid.json");

        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static IEnumerable<TestCaseData> GetEmptyCodeBlockTestData()
    {
        var tests = LoadJson("../../../../tests/emptyCodeBlocks.json");

        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static IEnumerable<TestCaseData> GetConditionsTestData()
    {
        var tests = LoadJson("../../../__tests__/conditions.json");

        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static IEnumerable<TestCaseData> GetStringConcatTestData()
    {
        var tests = LoadJson("../../../__tests__/stringConcat.json");

        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static IEnumerable<TestCaseData> GetRuntimeErrorTestData()
    {
        var tests = LoadJson("../../../__tests__/runtimeErrors.json");

        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static IEnumerable<TestCaseData> GetParseErrorTestData()
    {
        var tests = LoadJson("../../../__tests__/parseErrors.json");
        
        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static IEnumerable<TestCaseData> GetMemberTestData()
    {
        var tests = LoadJson("../../../__tests__/member.json");

        foreach (var testCase in tests.cases)
        {
            Project.Project project = CreateProject(tests, testCase);
            yield return new TestCaseData(project, testCase, tests.initialVars);
        }
    }

    private static TestFile LoadJson(string filePath)
    {
        using var r = new StreamReader(filePath);
        var json = r.ReadToEnd();
        return JsonConvert.DeserializeObject<TestFile>(json);
    }

    private static Dictionary<string, object>? ChangesByName(Project.Project project, Dictionary<string, TestVariable> initialVars,
        Dictionary<string, object>? changes)
    {
        if (changes == null || changes.Count == 0)
        {
            return null;
        }

        var changesByName = new Dictionary<string, object>();
        foreach (var varChange in changes)
        {
            changesByName[initialVars[varChange.Key].name] = varChange.Value;
        }

        return changesByName;
    }

    [Test]
    [TestCaseSource(nameof(GetValidTestData))]
    [TestCaseSource(nameof(GetEmptyCodeBlockTestData))]
    public void ValidTests(Project.Project project, TestCase testCase, Dictionary<string, TestVariable> initialVars)
    {
        Console.WriteLine("Testing Case: " + testCase.code);
        
        List<EventData> events = new List<EventData>();

        void OnEvent(string eventName)
        {
            var eventData = new EventData { name = eventName, args = new Dictionary<string, object>() };
            events.Add(eventData);
        }

        var i = new AwInterpreter(project, testCase.elementId, OnEvent);
        var output = i.RunScript(testCase.code);

        if (testCase.output != null)
        {
            Assert.That(output.Output, Is.EqualTo(testCase.output));
        }
        
        if (testCase.changes != null)
        {
            Assert.That(output.Changes, Is.EqualTo(testCase.changes));
        }
        
        if (testCase.events != null)
        {
            Assert.That(events.Count, Is.EqualTo(testCase.events.Count));
            for (int index = 0; index < events.Count; index++)
            {
                var expectedEvent = testCase.events[index];
                Assert.That(events[index].name, Is.EqualTo(expectedEvent.name));
                Assert.That(events[index].args, Is.EqualTo(expectedEvent.args));
            }
        }
    }

    [Test]
    [TestCaseSource(nameof(GetConditionsTestData))]
    public void ConditionTests(Project.Project project, TestCase testCase, Dictionary<string, TestVariable> initialVars)
    {
        Console.WriteLine("Testing Case: " + testCase.code);
        
        var i = new AwInterpreter(project, testCase.elementId);
        var output = i.RunScript(testCase.code);

        Assert.That(output.Result, Is.EqualTo(testCase.result));
    }

    [Test]
    public void ReportsWhetherInputIsACondition()
    {
        var project = new Project.Project(
            new List<Board>(),
            new List<Variable>(),
            new List<Component>()
        );
        var interpreter = new AwInterpreter(project);

        var scriptOutput = interpreter.RunScript("<p>Hello</p>");
        var conditionOutput = interpreter.RunScript("<pre><code>true</code></pre>");
        var emptyCodeOutput = interpreter.RunScript("<pre><code></code></pre>");

        Assert.That(scriptOutput.IsCondition, Is.False);
        Assert.That(conditionOutput.IsCondition, Is.True);
        Assert.That(emptyCodeOutput.IsCondition, Is.False);
    }

    [Test]
    [TestCaseSource(nameof(GetStringConcatTestData))]
    public void StringConcatTests(Project.Project project, TestCase testCase, Dictionary<string, TestVariable> initialVars)
    {
        Console.WriteLine("Testing Case: " + testCase.code);
        var i = new AwInterpreter(project, testCase.elementId);
        var output = i.RunScript(testCase.code);

        if (testCase.output != null)
        {
            Assert.That(output.Output, Is.EqualTo(testCase.output));
        }
        
        if (testCase.changes != null)
        {
            Assert.That(output.Changes, Is.EqualTo(testCase.changes));
        }
    }

    [Test]
    [TestCaseSource(nameof(GetRuntimeErrorTestData))]
    public void RuntimeErrorTests(Project.Project project, TestCase testCase, Dictionary<string, TestVariable> initialVars)
    {
        Console.WriteLine("Testing Case: " + testCase.code);
        var i = new AwInterpreter(project, testCase.elementId);
        Assert.Throws<RuntimeException>(() => i.RunScript(testCase.code));
    }

    [Test]
    [TestCaseSource(nameof(GetParseErrorTestData))]
    public void ParseErrorTests(Project.Project project, TestCase testCase, Dictionary<string, TestVariable> initialVars)
    {
        Console.WriteLine("Testing Case: " + testCase.code);
        var i = new AwInterpreter(project, testCase.elementId);
        Assert.Throws<ParseException>(() => i.RunScript(testCase.code));
    }

    [Test]
    [TestCaseSource(nameof(GetMemberTestData))]
    public void MemberTests(Project.Project project, TestCase testCase, Dictionary<string, TestVariable> initialVars)
    {
        Console.WriteLine("Testing Case: " + testCase.code);
        var i = new AwInterpreter(project, testCase.elementId);
        var output = i.RunScript(testCase.code);

        if (testCase.output != null)
        {
            Assert.That(output.Output, Is.EqualTo(testCase.output));
        }
        
        if (testCase.changes != null)
        {
            Assert.That(output.Changes, Is.EqualTo(testCase.changes));
        }
    }

    [Test]
    public void GlobalBoardAndComponentVariablesRemainDistinct()
    {
        var global = new Variable("global-health", "health", 100);
        var board = new Board("board-id", new List<INode>(), "board");
        board.AddVariable(new Variable("board-health", "health", 50));
        var component = new Component("component");
        component.AddVariable(new Variable("component-health", "health", 25));
        var project = new Project.Project(
            new List<Board> { board },
            new List<Variable> { global },
            new List<Component> { component }
        );

        var output = new AwInterpreter(project).RunScript(
            "<pre><code>show(health, \" \" , board.health, \" \" , component.health)</code></pre>" +
            "<pre><code>health = 101</code></pre>" +
            "<pre><code>board.health = 51</code></pre>" +
            "<pre><code>component.health = 26</code></pre>"
        );

        Assert.That(output.Output, Is.EqualTo("<p>100 50 25</p>"));
        Assert.That(output.Changes, Is.EqualTo(new Dictionary<string, object>
        {
            ["global-health"] = 101,
            ["board-health"] = 51,
            ["component-health"] = 26,
        }));
    }

    [Test]
    public void ResetAndResetAllCoverBoardAndComponentVariablesById()
    {
        var global = new Variable("global-health", "health", 100);
        var board = new Board("board-id", new List<INode>(), "board");
        board.AddVariable(new Variable("board-health", "health", 50));
        var component = new Component("component");
        component.AddVariable(new Variable("component-health", "health", 25));
        var project = new Project.Project(
            new List<Board> { board },
            new List<Variable> { global },
            new List<Component> { component }
        );

        var resetOutput = new AwInterpreter(project).RunScript(
            "<pre><code>reset(board.health, component.health)</code></pre>"
        );
        Assert.That(resetOutput.Changes, Is.EqualTo(new Dictionary<string, object>
        {
            ["board-health"] = 50,
            ["component-health"] = 25,
        }));

        var resetAllOutput = new AwInterpreter(project).RunScript(
            "<pre><code>resetAll(component.health)</code></pre>"
        );
        Assert.That(resetAllOutput.Changes, Is.EqualTo(new Dictionary<string, object>
        {
            ["global-health"] = 100,
            ["board-health"] = 50,
        }));
    }

    [Test]
    public void ResetAllWithoutArgumentsRestoresAllVariableDefaults()
    {
        var global = new Variable("global-health", "health", 100) { Value = 90 };
        var board = new Board("board-id", new List<INode>(), "board");
        board.AddVariable(new Variable("board-health", "health", 50) { Value = 40 });
        var component = new Component("component");
        component.AddVariable(new Variable("component-health", "health", 25) { Value = 15 });
        var project = new Project.Project(
            new List<Board> { board },
            new List<Variable> { global },
            new List<Component> { component }
        );

        var output = new AwInterpreter(project).RunScript(
            "<pre><code>resetAll()</code></pre>"
        );

        Assert.That(output.Changes, Is.EqualTo(new Dictionary<string, object>
        {
            ["global-health"] = 100,
            ["board-health"] = 50,
            ["component-health"] = 25,
        }));
    }

    [Test]
    public void ResetAllWithoutArgumentsHandlesAnEmptyProject()
    {
        var project = new Project.Project(new List<Board>(), new List<Variable>());

        var output = new AwInterpreter(project).RunScript(
            "<pre><code>resetAll()</code></pre>"
        );

        Assert.That(output.Changes, Is.Empty);
    }

    [Test]
    public void VariableRejectsNullValue()
    {
        Assert.Throws<ArgumentNullException>(() => new Variable("id", "name", null));
    }

    [Test]
    public void AttributeEnumValuesRemainSerializationCompatible()
    {
        Assert.That((int)IAttribute.DataType.Undefined, Is.EqualTo(0));
        Assert.That((int)IAttribute.DataType.StringPlainText, Is.EqualTo(1));
        Assert.That((int)IAttribute.DataType.StringRichText, Is.EqualTo(2));
        Assert.That((int)IAttribute.DataType.ComponentList, Is.EqualTo(3));
        Assert.That((int)IAttribute.DataType.AssetList, Is.EqualTo(4));
        Assert.That((int)IAttribute.DataType.Boolean, Is.EqualTo(5));
        Assert.That((int)IAttribute.DataType.Integer, Is.EqualTo(6));
        Assert.That((int)IAttribute.DataType.Float, Is.EqualTo(7));

        Assert.That((int)IAttribute.ContainerType.Undefined, Is.EqualTo(0));
        Assert.That((int)IAttribute.ContainerType.Component, Is.EqualTo(1));
        Assert.That((int)IAttribute.ContainerType.Element, Is.EqualTo(2));
        Assert.That((int)IAttribute.ContainerType.Board, Is.EqualTo(3));
    }

    [Test]
    public void NullContainerVariableCollectionsAreTreatedAsEmpty()
    {
        var global = new Variable("global", "global", 1);
        var board = new Board("board-id", new List<INode>(), "board");
        var component = new Component("component");

        typeof(Board)
            .GetField("<Variables>k__BackingField", BindingFlags.Instance | BindingFlags.NonPublic)!
            .SetValue(board, null);
        typeof(Component)
            .GetField("<Variables>k__BackingField", BindingFlags.Instance | BindingFlags.NonPublic)!
            .SetValue(component, null);

        var project = new Project.Project(
            new List<Board> { board },
            new List<Variable> { global },
            new List<Component> { component }
        );

        Assert.That(project.GetAllVariables(), Is.EqualTo(new[] { global }));
    }
}
}
