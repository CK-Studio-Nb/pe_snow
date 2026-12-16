#!/usr/bin/env python3
"""pe_snow 源码 -> GitHub 仓库 + 触发 Actions 云构建 + 拉回产物
用法:
  python3 gh_push.py push      上传源码并触发构建
  python3 gh_push.py status    看最近一次 run 状态
  python3 gh_push.py log       取最近一次 run 的日志尾部
  python3 gh_push.py pull      下载 artifact 解压到 build/
  python3 gh_push.py all       push + 等完成 + pull
"""
import base64, io, json, os, ssl, sys, time, zipfile
import urllib.request, urllib.error
from concurrent.futures import ThreadPoolExecutor

TOKEN = os.environ.get("GH_TOKEN", "")
OWNER = os.environ.get("GH_OWNER", "CK-Studio-Nb")
REPO = os.environ.get("GH_REPO", "pe_snow")
ROOT = os.environ.get("SRC_ROOT", "pe_snow")
BRANCH = "main"

CTX = ssl.create_default_context()
CTX.check_hostname = False
CTX.verify_mode = ssl.CERT_NONE


def api(method, path, body=None, timeout=60, raw=False):
    url = path if path.startswith("http") else "https://api.github.com" + path
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(url, data=data, method=method, headers={
        "Authorization": "Bearer " + TOKEN,
        "Accept": "application/vnd.github+json",
        "Content-Type": "application/json",
        "User-Agent": "agentpad-pe_snow",
        "X-GitHub-Api-Version": "2022-11-28",
    })
    try:
        with urllib.request.urlopen(req, timeout=timeout, context=CTX) as r:
            txt = r.read().decode("utf-8", "replace")
            return r.status, (txt if raw else (json.loads(txt) if txt.strip() else {}))
    except urllib.error.HTTPError as e:
        txt = e.read().decode("utf-8", "replace")
        return e.code, txt[:800]
    except Exception as e:
        return 0, str(e)


def collect():
    files = []
    for base, dirs, names in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in ("build", ".git", "__pycache__")]
        for n in names:
            if n.endswith((".o", ".tmp", ".log", ".so", ".a")):
                continue
            p = os.path.join(base, n)
            rel = os.path.relpath(p, ROOT).replace(os.sep, "/")
            with open(p, "rb") as f:
                files.append((rel, base64.b64encode(f.read()).decode()))
    files.sort()
    return files


def cmd_push():
    st, r = api("GET", "/repos/%s/%s" % (OWNER, REPO))
    if st == 200:
        print("repo exists:", r.get("full_name"))
    else:
        st, r = api("POST", "/user/repos", {"name": REPO, "private": False, "auto_init": False})
        print("create repo:", st)
        if st >= 300:
            return 1

    files = collect()
    print("files:", len(files))

    st, ref = api("GET", "/repos/%s/%s/git/ref/heads/%s" % (OWNER, REPO, BRANCH))
    parent = base_tree = None
    if st == 200:
        parent = ref["object"]["sha"]
        st2, cm = api("GET", "/repos/%s/%s/git/commits/%s" % (OWNER, REPO, parent))
        if st2 == 200:
            base_tree = cm["tree"]["sha"]
    else:
        s, _ = api("PUT", "/repos/%s/%s/contents/.gitignore" % (OWNER, REPO), {
            "message": "init", "branch": BRANCH,
            "content": base64.b64encode(b"build/\n*.o\n*.tmp\n").decode()})
        print("seed:", s)
        st, ref = api("GET", "/repos/%s/%s/git/ref/heads/%s" % (OWNER, REPO, BRANCH))
        if st == 200:
            parent = ref["object"]["sha"]
            st2, cm = api("GET", "/repos/%s/%s/git/commits/%s" % (OWNER, REPO, parent))
            if st2 == 200:
                base_tree = cm["tree"]["sha"]
        else:
            print("no branch:", st, str(ref)[:200])
            return 1

    entries = [None] * len(files)

    def up(i):
        rel, b64 = files[i]
        s, b = api("POST", "/repos/%s/%s/git/blobs" % (OWNER, REPO),
                   {"content": b64, "encoding": "base64"})
        if s >= 300:
            print("blob fail", rel, s, str(b)[:200])
            return
        entries[i] = {"path": rel, "mode": "100644", "type": "blob", "sha": b["sha"]}

    with ThreadPoolExecutor(max_workers=4) as ex:
        list(ex.map(up, range(len(files))))

    tree = {"tree": [e for e in entries if e]}
    if base_tree:
        tree["base_tree"] = base_tree
    st, tr = api("POST", "/repos/%s/%s/git/trees" % (OWNER, REPO), tree)
    if st >= 300:
        print("tree fail", st, str(tr)[:300])
        return 1

    msg = "pe_snow: %s" % time.strftime("%Y-%m-%d %H:%M:%S")
    body = {"message": msg, "tree": tr["sha"]}
    if parent:
        body["parents"] = [parent]
    st, cm = api("POST", "/repos/%s/%s/git/commits" % (OWNER, REPO), body)
    if st >= 300:
        print("commit fail", st, str(cm)[:300])
        return 1
    st, rf = api("PATCH", "/repos/%s/%s/git/refs/heads/%s" % (OWNER, REPO, BRANCH),
                 {"sha": cm["sha"], "force": True})
    print("push:", st)
    print("COMMIT_SHA=" + cm["sha"])
    return 0


def latest_run():
    st, d = api("GET", "/repos/%s/%s/actions/runs?per_page=1" % (OWNER, REPO))
    if st != 200 or not d.get("workflow_runs"):
        print("no runs", st, str(d)[:200])
        return None
    return d["workflow_runs"][0]


def cmd_status(wait=0):
    r = latest_run()
    if not r:
        return 1
    rid = r["id"]
    print("RUN", rid, r["status"], r.get("conclusion"), r["head_sha"][:8])
    t0 = time.time()
    while wait and r["status"] != "completed" and time.time() - t0 < wait:
        time.sleep(12)
        st, r = api("GET", "/repos/%s/%s/actions/runs/%d" % (OWNER, REPO, rid))
        print(" ", r["status"], r.get("conclusion"), flush=True)
    st, d = api("GET", "/repos/%s/%s/actions/runs/%d/jobs" % (OWNER, REPO, rid))
    for j in d.get("jobs", []):
        print("JOB", j["id"], j["conclusion"])
        for s in j["steps"]:
            print("   ", s["number"], s["name"], s["conclusion"])
    return 0 if r.get("conclusion") == "success" else 2


def cmd_log(lines=120):
    r = latest_run()
    if not r:
        return 1
    rid = r["id"]
    st, d = api("GET", "/repos/%s/%s/actions/runs/%d/jobs" % (OWNER, REPO, rid))
    for j in d.get("jobs", []):
        st, t = api("GET", "/repos/%s/%s/actions/jobs/%d/logs" % (OWNER, REPO, j["id"]), raw=True)
        if st != 200:
            print("log fail", j["id"], st, str(t)[:200])
            continue
        ls = t.splitlines()
        print("===== JOB %d (%s) tail %d =====" % (j["id"], j["conclusion"], lines))
        print("\n".join(ls[-lines:]))
    return 0


def cmd_pull(out="build"):
    r = latest_run()
    if not r:
        return 1
    rid = r["id"]
    st, d = api("GET", "/repos/%s/%s/actions/runs/%d/artifacts" % (OWNER, REPO, rid))
    arts = d.get("artifacts", [])
    if not arts:
        print("no artifacts")
        return 1
    os.makedirs(out, exist_ok=True)
    for a in arts:
        print("artifact:", a["name"], a["size_in_bytes"])
        url = a["archive_download_url"]
        req = urllib.request.Request(url, headers={
            "Authorization": "Bearer " + TOKEN, "User-Agent": "agentpad-pe_snow"})
        try:
            blob = urllib.request.urlopen(req, timeout=120, context=CTX).read()
        except Exception as e:
            print("download fail", e)
            continue
        zf = zipfile.ZipFile(io.BytesIO(blob))
        for n in zf.namelist():
            print("  ", n, zf.getinfo(n).file_size)
            if n.endswith(".so"):
                p = os.path.join(out, os.path.basename(n))
                with open(p, "wb") as f:
                    f.write(zf.read(n))
                print("  saved ->", p)
    return 0


if __name__ == "__main__":
    if not TOKEN:
        print("NO_TOKEN")
        sys.exit(1)
    cmd = sys.argv[1] if len(sys.argv) > 1 else "push"
    if cmd == "push":
        sys.exit(cmd_push())
    elif cmd == "status":
        w = int(sys.argv[2]) if len(sys.argv) > 2 else 0
        sys.exit(cmd_status(w))
    elif cmd == "log":
        sys.exit(cmd_log(int(sys.argv[2]) if len(sys.argv) > 2 else 120))
    elif cmd == "pull":
        sys.exit(cmd_pull(sys.argv[2] if len(sys.argv) > 2 else "build"))
    elif cmd == "all":
        rc = cmd_push()
        if rc:
            sys.exit(rc)
        time.sleep(6)
        rc = cmd_status(600)
        if rc == 0:
            cmd_pull("build")
        else:
            cmd_log(150)
        sys.exit(rc)
    else:
        print("unknown cmd", cmd)
        sys.exit(1)
