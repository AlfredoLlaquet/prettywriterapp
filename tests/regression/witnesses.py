"""Measure the baseline screen and prove that the visual and state checks reject bad results."""
import importlib.util
import json
import os
from pathlib import Path
import sys
from PIL import Image, ImageChops

sys.path.insert(0,str(Path(sys.argv[1]).resolve().parent))
module=importlib.util.spec_from_file_location("editing_driver",sys.argv[1])
driver=importlib.util.module_from_spec(module)
module.loader.exec_module(driver)
baseline,candidate,out=Path(sys.argv[2]).resolve(),Path(sys.argv[3]).resolve(),Path(sys.argv[4]).resolve()
out.mkdir(parents=True,exist_ok=True)


def load(folder,name):
    with Image.open(folder/(name+".png")) as image: return image.convert("RGB")


def ink(frame, paper):
    if frame.size != paper.size: raise AssertionError("The fixed screenshot region changed size")
    # Only pixels painted by the letters survive the subtraction.
    delta=ImageChops.difference(frame,paper)
    return {(x,y) for y in range(frame.height) for x in range(frame.width)
            if max(delta.getpixel((x,y)))>=18}


def locate(reference, frame, background):
    measured=ink(frame,background)
    if not measured: return {"result":"missing suffix","ink_pixels":0}
    def score(dy):
        moved={(x,y+dy) for x,y in reference}
        return len(measured & moved)/len(measured | moved)
    shift=max(range(-3,4),key=score)
    if score(shift)<.8: result="different glyphs"
    elif shift: result="suffix moved"
    else: result="aligned"
    return {"result":result,"offset_y":shift,"overlap":score(shift),"ink_pixels":len(measured)}


def luminance(rgb):
    def linear(v):
        v=v/255
        return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
    return sum(k*linear(v) for k,v in zip((.2126,.7152,.0722),rgb))


def readability(frame, background):
    ratios=[]
    for a,b in zip(frame.getdata(),background.getdata()):
        if a==b: continue
        lo,hi=sorted((luminance(a),luminance(b)));ratios.append((hi+.05)/(lo+.05))
    # Anti-aliasing also draws faint edges. Use the best-painted 5% of
    # glyph pixels and require enough ink to represent more than one dot.
    ratio=sorted(ratios)[int((len(ratios)-1)*.95)] if len(ratios)>=12 else 1
    return {"contrast":round(ratio,3),"result":"readable" if ratio>=4.5 else "unreadable footer","ink_pixels":len(ratios)}


def pixel_checks(folder):
    empty=load(folder,"suffix-empty");suggested=load(folder,"suffix-suggested")
    accepted=load(folder,"suffix-accepted");accepted_empty=load(folder,"suffix-accepted-empty")
    reference=ink(accepted,accepted_empty)
    if len(reference)<15: raise AssertionError("No reference glyphs were painted by the accepted word")
    # Build three controls from the accepted letters on the same captured
    # paper. Only their ink is moved or omitted. The coordinate system,
    # manuscript, background and neighboring characters stay fixed.
    aligned=accepted.copy()
    missing=accepted_empty.copy()
    shifted=accepted_empty.copy()
    for x,y in reference:
        if y+1<shifted.height: shifted.putpixel((x,y+1),accepted.getpixel((x,y)))
    shifted.save(folder/"deliberate-one-pixel-displacement.png")
    missing.save(folder/"deliberate-invisible-suffix.png")
    good=locate(reference,aligned,accepted_empty)
    missing_result=locate(reference,missing,accepted_empty)
    displaced=locate(reference,shifted,accepted_empty)
    assert good["result"]=="aligned" and good["offset_y"]==0,good
    assert missing_result["result"]=="missing suffix",missing_result
    assert displaced["result"]=="suffix moved" and displaced["offset_y"]==1,displaced
    footer={name:readability(load(folder,"footer-"+name),load(folder,"footer-"+name+"-blank"))
            for name in ("original","readable","unreadable")}
    assert footer["readable"]["result"]=="readable" and footer["unreadable"]["result"]=="unreadable footer",footer
    driver.write_json(folder/"pixels.json",{"units":"physical pixels","baseline_suffix":locate(reference,suggested,empty),
        "accepted_ink_pixels":len(reference),"aligned_control":good,"missing_control":missing_result,
        "displacement_control":displaced,"footer":footer})


def main():
    os.environ["PRETTYWRITER_SOURCE_COMMIT"]="cab2a678efe4aa6193b4be2cc0628b9a389a2d8e"
    checks,expected=driver.closing()
    try: driver.drive(baseline,out/"old-close","baseline-close",driver.BEGIN,checks,expected)
    except AssertionError:
        mismatch=json.loads((out/"old-close"/"first-difference.json").read_text())
        assert "close buttons" in mismatch.get("error", ""),mismatch
    else: raise AssertionError("The incoming close dialog was expected to expose different button labels")
    for scale in ("1","1.5"):
        folder=out/("baseline-scale-"+scale)
        os.environ["QT_SCALE_FACTOR"]=scale
        driver.drive(baseline,folder,"baseline-appearance","Tide ",[
            driver.step("appearance","",{})],None, config="[editor]\nlive-save=false\nreopen-last=false\ntheme=dark\n")
        pixel_checks(folder)
    os.environ["QT_SCALE_FACTOR"]="1"
    os.environ["PRETTYWRITER_SOURCE_COMMIT"]=os.environ.get("GITHUB_SHA","candidate")
    bad=[driver.step("inspect","",{"text":"This intentionally incorrect manuscript should be detected."})]
    try: driver.drive(candidate,out/"wrong-expectation","wrong-reference","real text",bad,None)
    except AssertionError:
        mismatch=json.loads((out/"wrong-expectation"/"first-difference.json").read_text())
        assert mismatch["step"]==1 and mismatch["observed"]["text"]=="real text",mismatch
    else: raise AssertionError("The wrong first editing step was accepted")
    print("Incoming dialog, visible pixels and first-step detection verified.")


if __name__=="__main__": main()
