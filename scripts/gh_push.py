#!/usr/bin/env python3
# pe_snow 源码 -> GitHub 仓库 + 触发 Actions 云构建
import base64, json, os, ssl, sys, time, urllib.request, urllib.error

TOKEN = os.environ.get("GH_TOKEN", "")
OWNER = os.environ.get("GH_OWNER", "CK-Studio-Nb")
REPO = os.environ.get("GH_REPO", "pe_snow")
ROOT = os.environ.get("SRC_ROOT", "pe_snow")
BRANCH = "main"

CTX = ssl.create_default_context()
CTX.check_hostname = False
CTX.verify_mode = ssl.CERT_NONE


def api(method, path, body=None, raw=False, timeout=60):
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
        return e.code, txt[:600]


def main():
    if not TOKEN:
        print("NO_TOKEN")
        return 1

    # 1) 仓库
    st, r = api("GET", "/repos/%s/%s" % (OWNER, REPO))
    if st == 200:
        print("repo exists:", r.get("full_name"), "default_branch=", r.get("default_branch"))
    else:
        st, r = api("POST", "/user/repos", {
            "name": REPO, "private": False, "auto_init": False,
            "description": "pe_snow - Android IL2CPP ESP overlay (aarch64)"
        })
        print("create repo:", st, (r if st < 300 else str(r)[:300]))
        if st >= 300:
            return 1

    # 2) 本地文件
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
    print("files:", len(files))
    for rel, _ in files:
        print("  -", rel)

    # 3) Git Data API 提交（一次提交，快）
    #    先拿默认分支引用；空仓库先落一个文件把 main 分支生出来
    st, ref = api("GET", "/repos/%s/%s/git/ref/heads/%s" % (OWNER, REPO, BRANCH))
    parent = None
    base_tree = None
    if st == 200:
        parent = ref["object"]["sha"]
        st2, cm = api("GET", "/repos/%s/%s/git/commits/%s" % (OWNER, REPO, parent))
        if st2 == 200:
            base_tree = cm["tree"]["sha"]
    else:
        print("empty repo -> seed branch via contents API")
        seed = api("PUT", "/repos/%s/%s/contents/.gitignore" % (OWNER, REPO), {
            "message": "init", "branch": BRANCH,
            "content": base64.b64encode(b"build/\n*.o\n*.tmp\n").decode(),
        })
        print("seed:", seed[0], str(seed[1])[:120])
        st, ref = api("GET", "/repos/%s/%s/git/ref/heads/%s" % (OWNER, REPO, BRANCH))
        if st == 200:
            parent = ref["object"]["sha"]
            st2, cm = api("GET", "/repos/%s/%s/git/commits/%s" % (OWNER, REPO, parent))
            if st2 == 200:
                base_tree = cm["tree"]["sha"]
        else:
            print("still no branch:", st, str(ref)[:200])
            return 1

    # 4) 逐个上传 blob（并行 4 线程）
    from concurrent.futures import ThreadPoolExecutor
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

    msg = "pe_snow: sources + actions workflow (%s)" % time.strftime("%Y-%m-%d %H:%M:%S")
    commit_body = {"message": msg, "tree": tr["sha"]}
    if parent:
        commit_body["parents"] = [parent]
    st, cm = api("POST", "/repos/%s/%s/git/commits" % (OWNER, REPO), commit_body)
    if st >= 300:
        print("commit fail", st, str(cm)[:300])
        return 1

    st, rf = api("PATCH", "/repos/%s/%s/git/refs/heads/%s" % (OWNER, REPO, BRANCH),
                 {"sha": cm["sha"], "force": True})
    print("push:", st, (rf if st < 300 else str(rf)[:300]))
    if st >= 300:
        return 1
    print("COMMIT_SHA=" + cm["sha"])
    print("REPO=https://github.com/%s/%s" % (OWNER, REPO))
    return 0


if __name__ == "__main__":
    sys.exit(main())
