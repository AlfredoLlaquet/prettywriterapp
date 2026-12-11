"""Run each reported editing failure on the starting revision and the tested executable."""
import contextlib
import importlib.util
import json
import os
from pathlib import Path
import sys

sys.path.insert(0,str(Path(sys.argv[1]).resolve().parent))
module = importlib.util.spec_from_file_location("editing_driver", sys.argv[1])
driver = importlib.util.module_from_spec(module)
module.loader.exec_module(driver)
baseline, candidate, out = (Path(arg).resolve() for arg in sys.argv[2:5])
incoming = sys.argv[5]
fixed = os.environ.get("PRETTYWRITER_SOURCE_COMMIT", os.environ.get("GITHUB_SHA"))
if not fixed:
    raise RuntimeError("Identify the tested source revision with PRETTYWRITER_SOURCE_COMMIT.")
out.mkdir(parents=True, exist_ok=True)
summary = []
failed = []
for name, source, steps, symptom in driver.editing_examples():
    before, after = out/name/"before", out/name/"after"
    before.mkdir(parents=True, exist_ok=True)
    try:
        # A startup error, missing toolkit plugin or unrelated earlier
        # discrepancy cannot count as reproducing the reported behavior.
        os.environ["PRETTYWRITER_SOURCE_COMMIT"] = incoming
        try:
            with (before/"expected-failure.log").open("w") as stream, contextlib.redirect_stderr(stream):
                driver.drive(baseline, before, name, source, steps, source)
        except AssertionError:
            problem = json.loads((before/"first-difference.json").read_text())
        else:
            raise AssertionError("The incoming executable unexpectedly passed.")
        if problem.get("step") != len(steps) or not (before/"first-difference.png").is_file():
            raise AssertionError("The incoming executable failed outside the specified step or left no screenshot.")
        if isinstance(symptom, str):
            if not problem.get("error", "").startswith(symptom):
                raise AssertionError(f"Expected {symptom} but observed {problem.get('error')}.")
            mismatch = problem["error"]
        else:
            actual = problem["observed"]
            wanted = problem["action"]["expect"]
            mismatch = {key: {"expected": value, "observed": actual.get(key)}
                        for key, value in wanted.items() if actual.get(key) != value}
            if set(mismatch) != symptom or problem.get("error"):
                raise AssertionError(f"Expected differences in {symptom} but observed {mismatch}.")
        os.environ["PRETTYWRITER_SOURCE_COMMIT"] = fixed
        driver.drive(candidate, after, name, source, steps, source)
        if (before/"steps.json").read_bytes() != (after/"steps.json").read_bytes():
            raise AssertionError("The two builds did not receive the same input.")
        summary.append({"case":name, "step":len(steps), "before":mismatch, "after":"passed"})
    except (OSError,ValueError,AssertionError) as error:
        print(f"{name}: {error}", file=sys.stderr)
        failed.append(name)
driver.write_json(out/"results.json", {"incoming":incoming, "tested":fixed, "demonstrated":summary, "failed":failed})
if failed:
    raise SystemExit(1)
print(f"Reproduced and verified {len(summary)} editing cases on the two revisions.")
