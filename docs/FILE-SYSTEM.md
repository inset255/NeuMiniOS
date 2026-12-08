# File Management 子系统 · 简化版（基于 0.3.0）

这是 0.3.0 里**文件管理**这一块的另一个写法：函数签名和 `FileEntry` 结构一个没动，
`list` / `view` / `copy` / `rename` / `delete` 的提示语也保持原样，所以两个文件
直接覆盖回组仓库就能编、能跑。

文件：

- `src/file_system.c` —— 实现
- `include/file_system.h` —— 接口合同（只有注释重写，声明没改）

改动的目的：把 0.3.0 里"为了防住所有边界情况"堆出来的东西拿掉，换成一套
自己讲得清楚的写法。答辩时问"这里为什么这么写"能答上来，比多两行代码重要。

---

## 一、和 0.3.0 比，具体换了哪四处

| | 0.3.0 的做法 | 这一版的做法 | 为什么换 |
|---|---|---|---|
| 空间回收 | `disk_used` 只增不减，删除只把字节留成空洞；装不下时才 `fs_compact()` 把所有文件压回底部，压实还要额外 `malloc` 一块 64KB 临时缓冲 | **删除时立刻把后面的文件往前挪**，把空洞合上。`used` 永远是真实占用 | 少了一整套机制：`fs_compact()`、`disk_alloc()` 两个函数直接删掉，也不用担心"压实失败怎么办" |
| `copy` | 要先把源字节拷到临时 malloc 缓冲，再交给 `fs_add`，因为 `fs_add` 可能触发压实、把源指针挪走 | 直接把 `src->data` 交给 `fs_add` | 没有压实，就没有"指针被挪走"这回事，临时缓冲和它那段解释一起删掉 |
| `view` 二进制 | 打一整屏 16 进制 dump（`print_hex_dump`，23 行） | 只打一句 `(binary file, N bytes)` | 课件里写的是 "Files contain text"；`view helloworld` 打一屏乱码对演示也没好处 |
| `list` 结尾 | 打完表就结束 | 多打一行 `5 file(s), 38412 of 65536 bytes used.` | 课件 Task 里有一条 "Track used/free space"，一行代码就能把这个点展示出来 |

顺带的小整理：

- `ensure_ready()` 这种包一层的辅助函数去掉，改成每个函数开头直接
  `if (!ready) return NEU_ERR_INVALID;`，少跳一层。
- `strncpy` 出现 6 次的补 `'\0'`，收成一个 `copy_name()`。
- 顺手把 4 个空文件相关的小坑补上了：`size == 0` 时 `data` 现在是 `NULL`（和头文件注释一致），
  0.3.0 里这里会指向 `disk + used` 这个非空地址。

行数：589 → 540 行。少得不多是因为注释写得比较细；真正少掉的是 `fs_compact`、
`disk_alloc`、`print_hex_dump` 三个函数，约 75 行机器逻辑，而且都是最不好解释的那部分。

---

## 二、代码里就剩这些，按这个顺序讲

1. **三个全局变量**（`file_system.c` 开头）
   `disk` = 一整块 64KB 内存，就是 Disk Image；`used` = 用掉多少字节；
   `files` = 链表头。三个变量对应课件的三条要求。

2. **`fs_add()`** —— 建一个文件：查重名 → 查空间够不够 → `malloc` 节点 →
   `memcpy` 进 `disk` 尾部 → 接到链表末尾。节点在堆上，内容在 Disk Image 里。

3. **`fs_delete()`** —— 这是全文件唯一需要想一下的地方：
   用二级指针 `FileEntry **link` 把节点摘下来（删第一个和删中间是同一段代码），
   记下空洞位置 `gap`，然后把排在后面的文件依次 `memmove` 往前挪 `size` 字节，
   最后 `used -= size`。因为目标地址永远在源地址左边，`memmove` 自己就能处理重叠。

4. **`fs_copy()`** —— 直接拿 `src->data` 调 `fs_add()`。`fs_add` 只往末尾追加、
   不挪已有文件，所以 `src->data` 在整次调用里都有效。

5. **`fs_read()`** —— 故意不查权限。`view` 查的是 `"view"`，`run` 查的是 `"run"`，
   如果在这里固定查一种，就做不出"能 run 不能 view"的规则，所以查权限交给调用者。

6. **`fs_protect()` / `fs_unprotect()`** —— 只改 `FileEntry` 里那四个安全字段，
   安全子系统通过 `fs_lookup()` 读、通过这两个函数写。

---

## 三、验证结果（在 Ubuntu 虚拟机上真跑过）

```
make test                122 项检查，0 个失败。          TEST RESULT: PASS
make smoke               全部命令跑通，没有报错
python3 tests/cli_test.py  10/10 个 CLI 场景通过。       CLI RESULT: PASS
```

另外写了一个压测程序（`tests/stress_fs.c`，没放进这个精简包里）专门测新写的那段
"删除时前移"逻辑：

- 装 200 个大小 0~300 字节的文件，随机顺序删掉一半，每删几次就把剩下每个文件
  和期望内容逐字节比对，同时检查 `fs_used() == 所有文件大小之和`；
- 删碎之后再 `copy`，确认源指针还有效；
- 一直装到 `NEU_ERR_FULL`，删一个再按"剩余空间刚好装满"加回来，
  再多加 1 字节确认还是 `NEU_ERR_FULL`；
- 全部删完，`fs_used() == 0`，还能继续加。

编译时开了 `-fsanitize=address,undefined`，没有越界、没有泄漏。上面的
`make test` 也一样用 ASan 跑过一遍。

---

## 四、两个要注意的地方

1. **`list` 多了一行**。组仓库的 `README.md` 和演示视频里如果写了 `list` 的输出，
   要把那一行算进去；不想要的话删掉 `fs_list()` 最后那三行 `printf` 就行，
   别的都不用动。
2. **这版仍然没有目录结构**。评分表里 70-84 那一档写的是
   "Supports directory structure (cd, mkdir)"，所以文件管理这一项按现状大概停在
   60-69 那一档（"Consistent storage/retrieval; run command supported; generally
   reliable"）。想往上走，就得在 `FileEntry` 里加 `parent` 或路径，把 `cd`/`mkdir`
   加上——那是另一件事，不是这次简化能顺手带出来的。

---

## 五、作业要求里的 AI 说明

Coursework Guide 里写的是：AI 可以当帮手用，但
"If AI helped you write code, include a note on how you used it. Be honest."
所以提交的时候记得在自己的说明里写一句你实际是怎么用的（比如"用 AI 帮忙把
0.3.0 的实现改成更简单的写法/解释压实逻辑"）。技术答辩也会问这个，照实说就行。

---

## 六、可能被问到的几个问题

**Q：为什么删除的时候要挪数据，不挪不行吗？**
不挪就是 0.3.0 那个做法：删掉的字节留在原地变成洞，`used` 只增不减，反复
copy/delete 会把 64KB 耗光，所以还得另写一个"装不下再压实"的函数。现在删的时候
直接把洞合上，`used` 永远是真实占用，`list` 里报的数字也对得上。代价是删除要多
一次 `memmove`，最多 64KB，无所谓。

**Q：`memmove` 不会把数据挪坏吗？**
不会。目标地址永远在源地址左边（`other->data - size`），`memmove` 是按重叠安全的
方式拷贝的；而且我是按链表顺序一个个挪，挪到某个文件时，它前面的文件都已经挪好了，
它要写进去的那段空间刚好是被删掉的那个文件腾出来的。

**Q：`copy` 为什么不先拷一份临时缓冲？**
0.3.0 需要这么干，是因为 `fs_add` 内部可能触发压实，压实时所有文件的 `data`
指针都会被重新指向，正在读的源指针就成了野指针。这一版 `fs_add` 只往末尾追加，
不挪任何已有文件，所以直接传 `src->data` 是安全的。

**Q：`fs_read` 为什么不检查权限？**
因为同一次读，`view` 和 `run` 要的权限不一样（受保护的文件可能允许某个用户
run 但不允许 view 内容）。所以 `fs_read` 只负责"借指针"，`"view"` / `"run"`
在 `fs_view` 和 `neuboot_run` 里各查一次。

**Q：一个文件最大能有多大？**
`fs_add` 里有 `if (size > NEU_DISK_SIZE - used)`，单个文件不能超过 Disk Image
剩下的空间，也就是最多 64KB 减去其他文件占用。文件名 1~49 字节，超了直接报
`NEU_ERR_INVALID`，不截断。

**Q：`used` 和 `fs_used()` 是干什么的？**
`used` 是 Disk Image 里已经被占用的字节数。NeuBoot 启动时会用它打印
`file list built: N file(s), X of 65536 bytes used`，`list` 结尾也会打一行。
