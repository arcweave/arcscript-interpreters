import { describe, expect, test } from 'vitest';
import { Interpreter, ParseError } from '../index.js';
import type { ArcscriptStateDef, VarValue } from '../index.js';
import fixture from '../../../tests/emptyCodeBlocks.json';

type EmptyCodeBlockCase = {
  code: string;
  output: string;
  changes: Record<string, VarValue>;
};

describe('empty code blocks', () => {
  test.each(fixture.cases as EmptyCodeBlockCase[])(
    'Tests script: $code',
    ({ code, output: expectedOutput, changes: expectedChanges }) => {
      const interpreter = new Interpreter({
        state: structuredClone(fixture.initialVars) as ArcscriptStateDef,
      });

      const { changes, output } = interpreter.runScript(code);

      expect(output).toEqual(expectedOutput);
      expect(changes).toEqual(expectedChanges);
    }
  );

  test('runs an empty code block as a script, not a condition', () => {
    const interpreter = new Interpreter({
      state: structuredClone(fixture.initialVars) as ArcscriptStateDef,
    });

    const { result } = interpreter.runScript('<pre><code></code></pre>');

    expect(result).toHaveProperty('script');
    expect(result).not.toHaveProperty('condition');
  });

  test('counts an empty code block as a line in error locations', () => {
    const interpreter = new Interpreter({
      state: structuredClone(fixture.initialVars) as ArcscriptStateDef,
    });
    const errorFor = (code: string) => {
      try {
        interpreter.parse(code);
      } catch (error) {
        return error;
      }
      return null;
    };

    const error = errorFor(
      '<pre><code></code></pre><pre><code>missing = 1</code></pre>'
    );

    expect(error).toBeInstanceOf(ParseError);
    expect((error as Error).message).toEqual(
      (
        errorFor(
          '<pre><code>x = 1</code></pre><pre><code>missing = 1</code></pre>'
        ) as Error
      ).message
    );
    expect((error as Error).message).toContain('at line 2, col 0');
  });
});
