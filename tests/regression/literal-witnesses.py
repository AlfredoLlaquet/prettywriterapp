"""Keep the first failure on the preceding editor and repeat the same steps on the amended editor."""
import contextlib
import importlib.util
import json
import os
from pathlib import Path
import sys

driver_path, baseline, candidate, output = (Path(arg).resolve() for arg in sys.argv[1:5])
sys.path.insert(0,str(driver_path.parent))
module=importlib.util.spec_from_file_location("editing_driver",driver_path)
driver=importlib.util.module_from_spec(module)
module.loader.exec_module(driver)
import literal_sessions
import area_sessions

incoming=sys.argv[5]
fixed=os.environ.get("PRETTYWRITER_SOURCE_COMMIT") or os.environ["GITHUB_SHA"]
demonstrated=[]
failures=[]
cases = literal_sessions.followup_witnesses if "--checkpoint" in sys.argv[6:] else literal_sessions.witnesses
if "--area" in sys.argv[6:]: cases = area_sessions.witnesses
for case,source,steps,settings,symptom in cases(driver):
    before=output/case/"before";before.mkdir(parents=True,exist_ok=True)
    after=output/case/"after"
    try:
        os.environ["PRETTYWRITER_SOURCE_COMMIT"]=incoming
        try:
            with (before/"expected-failure.log").open("w") as log,contextlib.redirect_stderr(log):
                driver.drive(baseline,before,case,source,steps,source,settings)
        except AssertionError:
            failure=json.loads((before/"first-difference.json").read_text())
        else:
            raise AssertionError("The preceding version passed the new assertion.")
        if failure.get("step")!=len(steps) or not (before/"first-difference.png").is_file():
            raise AssertionError("Failed on an earlier action or omitted the screenshot.")
        expected=failure["action"]["expect"]
        different=[key for key,value in expected.items() if failure["observed"].get(key)!=value]
        if failure.get("error")!=symptom and (failure.get("error") or symptom not in different):
            raise AssertionError("Unrelated failure: "+str(failure.get("error") or different))
        os.environ["PRETTYWRITER_SOURCE_COMMIT"]=fixed
        driver.drive(candidate,after,case,source,steps,source,settings)
        if (before/"steps.json").read_bytes()!=(after/"steps.json").read_bytes():
            raise AssertionError("The two executables received different editing steps.")
        demonstrated.append({"case":case,"step":len(steps),"symptom":symptom,"different":different})
    except (AssertionError,ValueError,OSError) as err:
        print(f"{case}: {err}",file=sys.stderr);failures.append(case)
driver.write_json(output/"results.json",{"incoming":incoming,"tested":fixed,"demonstrated":demonstrated,"failed":failures})
if failures:raise SystemExit(1)
print(f"Verified {len(demonstrated)} matched failures and corrections.")
