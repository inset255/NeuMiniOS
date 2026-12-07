# NeuMiniOS 多人协作指南

一句话概括：**每个人本地都有一份完整仓库，提交先落在本地，`push` 之后别人才看得到；
`main` 始终保持可编译、测试全绿，任何改动都走分支 + Pull Request。**

配套文档：

- 单人的日常操作（提交规范、撤销回退、换行约定、报错速查） → [GIT_WORKFLOW.md](GIT_WORKFLOW.md)
- 四个人各改哪些文件 → [MODULES.md](MODULES.md)
- 环境怎么装 → [SETUP.md](SETUP.md)

---

## 1. 先建立正确的心智模型

最大的误解是「Git 像网盘，文件存在服务器上」。**不是的。**

```text
        GitHub（远程仓库 = 团队的唯一真相）
           ↑ git push            ↓ git pull
        ┌────────────────────────────────────────┐
        │  你的本地仓库（完整历史，别人的提交也都在这）│
        │    ├─ 工作区     你正在编辑的文件         │
        │    ├─ 暂存区     git add 过的文件        │
        │    └─ 提交历史   每一次 commit           │
        └────────────────────────────────────────┘
```

三句话记住全部：

1. **每个人本地都是一份完整仓库**，包括全部历史，不是「签出某个文件」。
2. **提交先落在本地**，`git push` 之后才进入远程。你不 push，别人就看不到。
3. **没有文件锁**。两个人可以同时改同一份代码，代价是合并时要处理差异。

---

## 2. 一次性准备

### 2.1 仓库所有者：先把队友加进来

GitHub → 仓库 → **Settings → Collaborators → Add people** → 输入队友的 GitHub 用户名或邮箱。

> 这一步不做，队友连 `git push` 的权限都没有，只能 fork 后提 PR。
> 加完后队友会收到邮件邀请，需要**点接受**才生效。

### 2.2 每个成员：克隆一次

```bash
git clone git@github.com:inset255/NeuMiniOS.git
cd NeuMiniOS
```

没有配 SSH 的人可以先 `git clone https://github.com/inset255/NeuMiniOS.git`，
但**后续建议切到 SSH**（部分网络环境下 HTTPS 会在传输中被中断，见 GIT_WORKFLOW.md 第 10 节）。

### 2.3 每个成员：配置自己的身份

```bash
git config user.name  "张三"
git config user.email "zhangsan@example.com"
```

- 名字随意，会显示在提交记录里
- **邮箱必须和 GitHub 账号绑定**，否则贡献不会统计到你名下
- 这是**每台机器各配一次**，不是共享设置

### 2.4 每个成员：生成 SSH 密钥

```bash
ssh-keygen -t ed25519 -C "zhangsan-github"
# 一路回车，然后把公钥内容贴到 https://github.com/settings/keys
cat ~/.ssh/id_ed25519.pub
```

验证：

```bash
ssh -T git@github.com
# 期望：Hi <你的用户名>! You've successfully authenticated...
```

---

## 3. 日常循环（核心就这几条）

### 3.1 标准六步

```bash
# ① 每天开工第一件事：同步
git switch main
git pull

# ② 开自己的分支（不要直接在 main 上改）
git switch -c feat/process-management

# ③ 写代码，每完成一小块就提交一次
git add src/process.c include/process.h
git commit -m "feat(process): 实现 process_create 的 fork + execl"

# ④ 推到远端
git push -u origin feat/process-management
```

⑤ 到网页上开 **Pull Request** → CI 自动跑 → 队友看一眼 → 点 Merge

⑥ 合并后回到 main 再同步一次：

```bash
git switch main
git pull
```

### 3.2 为什么必须先 pull

这是新手最常见的事故：本地落后于远端，直接 `git push` 会被拒绝：

```text
! [rejected]  main -> main (fetch first)
```

看到这个**不要慌，更不要加 `--force`**——强推会把别人的提交冲掉。正确做法：

```bash
git pull --rebase
git push
```

### 3.3 分支命名

| 前缀 | 用途 | 例子 |
|---|---|---|
| `feat/` | 新功能 | `feat/process-management` |
| `fix/` | 修 bug | `fix/fs-copy-leak` |
| `docs/` | 只改文档 | `docs/setup-fix` |
| `test/` | 只改测试 | `test/cli-edge-cases` |

分支名用**英文小写 + 连字符**，别用中文和空格。

---

## 4. 冲突：什么时候发生、怎么解决

### 4.1 只有一种情况会冲突

**两个人改了同一个文件的同一区域。**

| 情况 | 结果 |
|---|---|
| A 改 `src/process.c`，B 改 `src/file_system.c` | ✅ 完全无冲突，自动合并 |
| A 和 B 在不同函数里各加了几行 | ✅ 通常自动合并 |
| A 和 B 都改了 `src/main.c` 第 42 行 | ❌ 冲突，需要人来判断 |

### 4.2 冲突长什么样

Git 会把两个版本都塞进文件，用三行标记隔开：

```c
<<<<<<< HEAD
    status = security_check("delete", name);
=======
    if (!security_is_admin()) return NEU_ERR_PERMISSION;
>>>>>>> origin/main
```

含义：`HEAD` 是你的版本，`origin/main` 是远端已有的版本。

### 4.3 解决步骤

```bash
git pull --rebase          # 拉取，会提示哪些文件冲突

# 用编辑器打开冲突文件，手工合并成你真正想要的最终版本，
# 然后把 <<<<<<<  =======  >>>>>>> 这三行标记全部删掉

git add <冲突文件>          # 标记为「已解决」
git rebase --continue      # 继续
```

如果实在搞乱了，可以随时**全身而退**：

```bash
git rebase --abort         # 回到冲突发生之前，当无事发生
```

### 4.4 怎么预防

1. **按文件分工**（见第 5 节），这是最有效的手段
2. **小步提交、频繁合入**，别攒一周再合
3. **开工前先 pull**，让别人已经合进去的改动先落地
4. **不碰不属于自己的文件**，要改先商量

---

## 5. 映射到本项目

[docs/MODULES.md](MODULES.md) 已经把文件边界划清楚了，照它做，冲突概率极低：

| 负责人 | 只改这两个文件 | 冲突风险 |
|---|---|---|
| 组员 1（进程管理） | `include/process.h`、`src/process.c` | 低 |
| 组员 2（文件管理） | `include/file_system.h`、`src/file_system.c` | 低 |
| 组员 3（安全） | `include/security.h`、`src/security.c` | 低 |
| 组员 4（NeuBoot） | `include/neuboot.h`、`src/neuboot.c` | 低 |
| **全组共管** | `src/main.c`、`src/common.c`、`include/neu_common.h` | **高** |

### 高风险区的对策

**`src/main.c`（CLI 主循环）**
指定**一个主笔人**。其他人需要加命令、调输出格式，通过提需求让主笔人改，
不要四个人同时改这个文件。

**`include/neu_common.h`（状态码、容量常量）**
四个人都依赖它。要加状态码或改常量，**先在群里说一声**，改完立刻 push，
其他人马上 pull。别自己闷头加一个 enum 值。

**`tests/` 和 `docs/`**
一般不会冲突，但如果重写测试，先确认别人的测试改动已经合进去了。

---

## 6. 三个应该马上配的团队设置

### 6.1 保护 main 分支

仓库 → **Settings → Branches → Add branch protection rule** → 分支名填 `main`，勾选：

- ✅ **Require a pull request before merging**（必须走 PR）
- ✅ **Require status checks to pass before merging**（CI 必须绿）
  - 搜索并选中 `Linux / gcc + make`（就是我们 CI 里的作业名）
- ✅ **Do not allow bypassing the above settings**（连管理员也不能跳）

配好之后，任何人不走 PR 都推不进 `main`，CI 不绿也合不了。

### 6.2 用 PR 做代码评审

PR 不是走过场。别人看你的改动时经常能发现：

- 出错路径没释放内存
- 某个操作入口忘了调 `security_check()`
- 边界条件没过（空文件、超长文件名、进程满 5 个）

对评分作业来说，这类问题很致命。**合并前至少让一个人看过。**

### 6.3 用 Git 证明每个人的贡献

答辩或评分被问「这块谁做的」，用这些命令导出证据：

```bash
git shortlog -sn                          # 每人提交数排名
git log --author="张三" --oneline          # 某个人的全部提交
git log --oneline -- src/process.c        # 某个文件被谁改过
git blame src/security.c                  # 逐行看是第几号提交改的
```

`git blame` 尤其有用：它能精确到每一行是哪次提交、谁提交的。

---

## 7. 事故速查表

| 事故 | 正确处理 | 千万别做 |
|---|---|---|
| `! [rejected] ... (fetch first)` | `git pull --rebase` 后再 push | ❌ `git push --force`，会冲掉别人的提交 |
| 手滑把没写完的代码推到 main | `git revert <hash>` 再 push 一条反向提交 | ❌ `git reset --hard` 后强推 |
| 提交了大文件或构建产物 | `git rm --cached <file>` + 补 `.gitignore` | ❌ 继续往后提交，仓库越来越胖 |
| 发现覆盖了队友的改动 | `git log` 找到丢失的提交，`git cherry-pick` 救回来 | ❌ 重新手打一遍 |
| 改到一半要切去修 bug | `git stash` 存起来，回来 `git stash pop` | ❌ 直接切分支，改动跟着跑过去 |
| 合并完发现 main 坏了 | 看 CI 红在哪一步，本地复现后修，再提 PR | ❌ 假装没看见，继续往后开发 |

---

## 8. 截止前的检查清单

距 `2026-12-16 23:59 CST` 交作业还有时间，按这个顺序做：

- [ ] 队友都已加入 Collaborators 并接受了邀请
- [ ] 每个人的 `git config user.email` 都和 GitHub 账号一致
- [ ] `main` 已开启分支保护，要求 PR + CI 通过
- [ ] 每个人的分支从最新 `main` 切出，不是从旧提交切出
- [ ] 合并前本地跑过 `make check && python3 tests/cli_test.py`
- [ ] 打完里程碑 tag：

  ```bash
  git tag -a v0.3.0 -m "官方规格迁移完成"
  git push --tags
  ```

  之后要回到这个状态：`git switch --detach v0.3.0`

- [ ] 最后一次全绿：CI 的 Actions 页面最近一次运行是绿勾

---

## 9. 一个完整场景演练

假设 A 和 B 同时开工，看协作是怎么跑通的。

**A 这边（改进程管理）**

```bash
git switch main && git pull
git switch -c feat/process-management
# 改 src/process.c ...
git add src/process.c
git commit -m "feat(process): 实现 process_create"
git push -u origin feat/process-management
# → 网页开 PR → CI 绿 → 合并
```

**B 这边（改文件管理，与 A 同时）**

```bash
git switch main && git pull
git switch -c feat/file-system
# 改 src/file_system.c ...
git add src/file_system.c
git commit -m "feat(fs): 实现 Disk Image 与链表"
git push -u origin feat/file-system
# → 网页开 PR → CI 绿 → 合并
```

**结果：零冲突。** 因为两人改的是不同文件，Git 自动合并两条分支的改动。

**如果他们都要改 `src/main.c` 呢？**

那就会在合并第二条 PR 时冲突。所以第 5 节才强调：`main.c` 必须有唯一主笔人。
