// SPDX-License-Identifier: Apache-2.0
// Node-only component test: exercise the same parser used by the local viewer.
import fs from "node:fs";
import vm from "node:vm";
import assert from "node:assert/strict";
const html = fs.readFileSync(new URL("../docs/replay.html",import.meta.url),"utf8");
const script = html.split("<script>")[1].split("</script>")[0];
new vm.Script(script);
const parse = vm.runInNewContext(script.slice(script.indexOf("const phases"),
    script.indexOf("for(const [name,color]")) +
    script.slice(script.indexOf("const limit="),script.indexOf("function shape")) +
    "\nparse", {}, {timeout: 1000});
for (const [mode,n] of Object.entries({forward:139,reverse:139,fault:32,dropout:65})){
    const csv = html.split('id="'+mode+'">')[1].split("</script>")[0];
    const frames = parse(csv);
    assert.equal(frames.length,n);
    assert.ok(frames.every(f=>f.length===6));
    assert.equal(parse("\uFEFF"+csv.replaceAll("\n","\r\n")).length,n);
    assert.throws(()=>parse(csv.replace("0,2,","0,1,")));
    assert.throws(()=>parse(csv.replace("0,2,","0,7,")));
    assert.throws(()=>parse(csv.replace("wait","<img>")));
    assert.throws(()=>parse(csv.replace("wait,0","wait,1001")));
    assert.throws(()=>parse(csv.replace("wait,0","wait,NaN")));
    assert.throws(()=>parse(csv.trim().split("\n").slice(0,-1).join("\n")));
}
console.log("PASS: viewer script syntax, sample CSV and invalid inputs");

// Exercise the rendering and control logic in a minimal in-memory DOM fixture.
function element() {
    return {
        children: [], style: {}, value: "", textContent: "",
        append(child) { this.children.push(child); },
        setAttribute(k,v) { this[k] = v; },
        insertRow() { const r=element(); this.append(r); return r; },
        insertCell() { return this.insertRow(); },
        getContext() { return { fillRect() {} }; }
    };
}
const nodes = new Map(Array.from(html.matchAll(/\bid="([^"]+)"/g), m=>[m[1],element()]));
const get = id=>nodes.get(id);
for (const mode of ["forward","reverse","fault","dropout"]) {
    get(mode).textContent=html.split('id="'+mode+'">')[1].split("</script>")[0];
}
get("scenario").value="forward";
get("scenario").selectedOptions=[{textContent:"demo"}];
get("rate").value="10";
get("direction").value="1";
let timer;
const document={
    getElementById:get, createElement:element, createElementNS:element,
    querySelectorAll:()=>[], addEventListener() {}
};
vm.runInNewContext(script, {document,setInterval:fn=>timer=fn,
    clearInterval:()=>timer=null}, {timeout:2000});
assert.equal(get("error").textContent,"");
assert.equal(get("pairs").children.length,6);
assert.equal(get("seek").max,138);
const phase = i=>get("data").children[0].children[i].textContent;
get("next").onclick();
assert.equal(phase(1),"收回");
get("play").onclick();
timer();
assert.equal(get("seek").value,2);
get("play").onclick();
assert.equal(timer,null);
get("scenario").value="reverse";
await get("scenario").onchange();
get("next").onclick();
assert.equal(phase(6),"收回");
get("scenario").value="fault";
await get("scenario").onchange();
get("seek").value="31";
get("seek").oninput();
assert.equal(phase(2),"故障");
assert.equal(phase(1),"停止");
assert.equal(get("error").textContent,"");
console.log("PASS: in-memory viewer controls, state table and scene changes");
