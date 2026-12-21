# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# PyPy's threads and JIT under Mast: eight threads of arithmetic, then JSON, hashing, regular expressions, sorting and
# a file. `run.sh` checks each line against CPython on the Mac, but for the platform, the folder and the time.
import threading, time, os, sys, json, hashlib, re, random
t0 = time.time()
def work(n, out, i):
    s = 0
    for k in range(n):
        s += k * k % 7
    out[i] = s
out = [0] * 8
ts = [threading.Thread(target=work, args=(300000, out, i)) for i in range(8)]
for t in ts: t.start()
for t in ts: t.join()
print("threads", sum(out))
d = {str(i): [i, i * 2, {"x": i}] for i in range(20000)}
s = json.dumps(d)
print("json", len(s), json.loads(s)["123"][2]["x"])
print("sha", hashlib.sha256(b"abc").hexdigest()[:16])
print("re", len(re.findall(r"\d+", s)))
random.seed(1)
l = [random.random() for _ in range(200000)]
l.sort()
print("sort", round(l[0], 6) >= 0)
print("cwd", os.getcwd()[:3], "platform", sys.platform)
with open("pypy-test.txt", "w") as f: f.write("hi\n" * 1000)
print("file", os.path.getsize("pypy-test.txt"))
os.remove("pypy-test.txt")
print("time", round(time.time() - t0, 2))
