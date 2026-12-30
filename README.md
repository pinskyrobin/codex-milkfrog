# 奶蛙 · Codex 桌宠

戴着粉睡帽的奶蛙，忙时陪你敲键盘，闲时偷吃一块饼干。

![奶蛙依次展示敲键盘、吃饼干、挥手、跑步和视线跟随](preview/naiwa.gif)

预览从左到右依次是敲键盘、吃饼干、挥手、跑步和视线跟随。桌面上只会出现一只奶蛙。

## 安装到 Codex

适用于支持本地自定义桌宠的 Codex 桌面端。下文以 macOS 为例。只需复制 [naiwa](naiwa/) 文件夹，无需安装依赖。

1. 在 GitHub 点击 **Code → Download ZIP**，解压后打开 `codex-milkfrog-main`。
2. 在 Finder 按 `⌘ ⇧ G`，输入 `~/.codex`。如果没有 `pets` 文件夹，先创建它。设置过 `CODEX_HOME` 的用户请改用该目录。
3. 将整个 `naiwa` 文件夹复制到 `pets` 下。若同名目录已存在，先把旧版移到其他目录备份。
4. 打开 **设置 → Pets（桌宠）**，选中 **奶蛙**。如果列表还没刷新，等当前任务完成后完全退出并重新打开应用。
5. 如果桌宠还没有显示，在输入框中输入 `/pet`，或在命令菜单中选择 **Show pet**。再次输入 `/pet` 可以隐藏。

安装后的目录结构如下。注意不要多套一层仓库目录。

```text
~/.codex/pets/naiwa/
├── pet.json
└── spritesheet.webp
```

### 已经克隆仓库时

在仓库根目录运行下面的命令可以完成文件复制。命令会保留已有的同名目录。复制后按上面第 4、5 步选择并显示奶蛙。

```sh
pets="${CODEX_HOME:-$HOME/.codex}/pets"
mkdir -p "$pets" &&
  mkdir "$pets/naiwa" &&
  cp naiwa/pet.json naiwa/spritesheet.webp "$pets/naiwa/"
```

## 使用与排查

- **调整大小**　打开 **设置 → Pets → Customize**，调整 **Pet size**。拖动桌宠可以改变位置。
- **找不到奶蛙**　检查两个文件是否直接放在 `pets/naiwa/` 下，并确认应用版本和工作区允许使用自定义桌宠。参见 [OpenAI 桌宠说明](https://developers.openai.com/codex/pets)。
- **恢复原来的桌宠**　在设置里切回原来的角色即可。要彻底移除奶蛙，再删除 `pets/naiwa/` 文件夹。

## 素材说明

[pet.json](naiwa/pet.json) 声明角色名称与动画版本。[spritesheet.webp](naiwa/spritesheet.webp) 是一张带透明背景的无损 WebP，采用 Codex V3 布局，尺寸为 1536 × 3536 像素。77 个有效画格包含 8 个移动方向、16 个注视方向，以及挥手、跳跃、等待输入、工作和检查结果等动作。预览 GIF 只用于展示。

这是基于奶蛙形象制作的非官方二创，供个人使用。仓库仅包含桌宠成品、预览和说明。
