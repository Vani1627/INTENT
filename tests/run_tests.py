import pathlib
import subprocess
import sys
import tempfile


HEADER_LINES = 4
SUCCESS_LINE = "Execution completed successfully."


def run_program(interpreter, directory, source, name="case.in"):
    source_path = pathlib.Path(directory) / name
    source_path.write_text(source, encoding="utf-8")
    return subprocess.run(
        [str(interpreter), str(source_path)],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )


def output_lines(result):
    lines = result.stdout.splitlines()
    if len(lines) >= HEADER_LINES:
        lines = lines[HEADER_LINES:]
    if lines and lines[-1] == SUCCESS_LINE:
        lines.pop()
    return lines


def check(name, condition, detail=""):
    if not condition:
        raise AssertionError("{} failed{}".format(name, ": " + detail if detail else ""))
    print("PASS {}".format(name))


def main():
    if len(sys.argv) != 2:
        print("Usage: python tests\\run_tests.py <intent.exe>", file=sys.stderr)
        return 2
    interpreter = pathlib.Path(sys.argv[1]).resolve()
    if not interpreter.is_file():
        print("Interpreter executable not found: {}".format(interpreter), file=sys.stderr)
        return 2

    project_root = pathlib.Path(__file__).resolve().parents[1]
    samples = [
        "examples/hello.in",
        "examples/compiler_test.in",
        "examples/extended_test.in",
        "examples/functions_test.in",
        "examples/v1_features.in",
        "examples/modules.in",
        "examples/arrays_scope.in",
    ]
    for sample in samples:
        completed = subprocess.run(
            [str(interpreter), str(project_root / sample)],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        check("example {}".format(sample),
              completed.returncode == 0,
              completed.stderr + completed.stdout)

    with tempfile.TemporaryDirectory(prefix="intent-tests-") as temp:
        result = run_program(
            interpreter, temp,
            'number age = 24\nstring name = "INTENT"\nboolean ready = true\n'
            'number[] marks = [10, 20, 30]\n'
            'show age + 1\nshow name\nshow ready\nshow marks[1]\n'
            'marks[1] = 25\nshow length(marks)\nshow marks[1]\n'
            'function add(number a, number b) {\n return a + b\n}\n'
            'show add(2, 3)\n'
            'if age > 18 {\n show "adult"\n} else {\n show "minor"\n}\n'
            'number count = 0\nwhile count < 2 {\n count = count + 1\n}\nshow count\n',
            "compatibility.in",
        )
        check("v0.11 compatibility", result.returncode == 0 and output_lines(result) ==
              ["25", "INTENT", "true", "20", "3", "25", "5", "adult", "2"],
              result.stderr + result.stdout)

        result = run_program(
            interpreter, temp,
            'show not false and true or false\n'
            'show false and (1 / 0 == 0)\n'
            'show true or (1 / 0 == 0)\n',
            "logical.in",
        )
        check("logical operators and short circuit",
              result.returncode == 0 and output_lines(result) == ["true", "false", "true"],
              result.stderr + result.stdout)

        result = run_program(
            interpreter, temp,
            'number value = 1\n'
            'if true {\n number value = 9\n show value\n}\n'
            'show value\n'
            'number i = 0\nnumber total = 0\n'
            'while i < 7 {\n i = i + 1\n'
            ' if i == 2 {\n  continue\n }\n'
            ' if i == 6 {\n  break\n }\n'
            ' total = total + i\n'
            '}\nshow total\n',
            "scope-loop.in",
        )
        check("block scopes and loop control",
              result.returncode == 0 and output_lines(result) == ["9", "1", "13"],
              result.stderr + result.stdout)

        result = run_program(
            interpreter, temp,
            'function factorial(number n) {\n'
            ' if n <= 1 {\n  return 1\n }\n'
            ' return n * factorial(n - 1)\n'
            '}\n'
            'show factorial(6)\n'
            'show length("hello")\n'
            'show abs(-4)\nshow sqrt(81)\nshow min(3, 8)\nshow max(3, 8)\n'
            'show toString(true)\nshow toNumber("12.5")\n',
            "functions-builtin.in",
        )
        check("recursive functions and built-ins",
              result.returncode == 0 and output_lines(result) ==
              ["720", "5", "4", "9", "3", "8", "true", "12.5"],
              result.stderr + result.stdout)

        (pathlib.Path(temp) / "helper.in").write_text(
            "function triple(number n) {\n return n * 3\n}\n", encoding="utf-8"
        )
        result = run_program(
            interpreter, temp,
            'import "helper.in"\nshow triple(7)\n',
            "importer.in",
        )
        check("relative module import",
              result.returncode == 0 and output_lines(result) == ["21"],
              result.stderr + result.stdout)

        result = run_program(
            interpreter, temp,
            'show writeFile("data.txt", "hello")\n'
            'show appendFile("data.txt", " world")\n'
            'show fileExists("data.txt")\nshow readFile("data.txt")\n',
            "file-io.in",
        )
        check("file input and output",
              result.returncode == 0 and output_lines(result) ==
              ["true", "true", "true", "hello world"],
              result.stderr + result.stdout)

        result = run_program(interpreter, temp, 'show missingValue\n', "error.in")
        check("runtime error line number",
              result.returncode != 0 and "Line 1:" in result.stderr and
              "Undefined variable: missingValue" in result.stderr,
              result.stderr + result.stdout)

        result = run_program(interpreter, temp, "break\n", "invalid-break.in")
        check("reject break outside loop",
              result.returncode != 0 and "Line 1:" in result.stderr and
              "only valid inside a loop" in result.stderr,
              result.stderr + result.stdout)

        result = run_program(
            interpreter, temp,
            'number[] values = [1]\nshow values[999999999999999999999]\n',
            "large-index.in",
        )
        check("reject oversized array index safely",
              result.returncode != 0 and "Array index out of bounds" in result.stderr,
              result.stderr + result.stdout)

        result = run_program(
            interpreter, temp, "show " + ("9" * 400) + "\n",
            "large-literal.in",
        )
        check("numeric literal diagnostic includes line",
              result.returncode != 0 and "Line 1:" in result.stderr and
              "invalid numeric literal" in result.stderr,
              result.stderr + result.stdout)

    print("All INTENT tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
