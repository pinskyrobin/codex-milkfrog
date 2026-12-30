# 奶蛙 · Codex 桌宠

**简体中文** · [English](README.en.md) · [允许个人办公使用](#许可与办公使用)

戴着粉睡帽的奶蛙，忙时陪你敲键盘，闲时偷吃一块饼干。

**[直接下载奶蛙 v1.0.0（ZIP）](https://github.com/pinskyrobin/codex-milkfrog/releases/download/v1.0.0/milkfrog-v1.0.0.zip)** · [更新说明](https://github.com/pinskyrobin/codex-milkfrog/releases/tag/v1.0.0)

![奶蛙依次展示敲键盘、吃饼干、挥手、跑步和视线跟随](preview/milkfrog.gif)

预览从左到右依次是敲键盘、吃饼干、挥手、跑步和视线跟随。桌面上只会出现一只奶蛙。

## 安装到 Codex

适用于支持本地自定义桌宠的 Codex 桌面端。下文以 macOS 为例。只需复制 [milkfrog](milkfrog/) 文件夹，无需安装依赖。

1. 解压下载的 [`milkfrog-v1.0.0.zip`](https://github.com/pinskyrobin/codex-milkfrog/releases/download/v1.0.0/milkfrog-v1.0.0.zip)，得到 `milkfrog` 文件夹。
2. 在 Finder 按 `⌘ ⇧ G`，输入 `~/.codex`。如果没有 `pets` 文件夹，先创建它。设置过 `CODEX_HOME` 的用户请改用该目录。
3. 将整个 `milkfrog` 文件夹复制到 `pets` 下。若同名目录已存在，先把旧版移到其他目录备份。
4. 打开 **设置 → Pets（桌宠）**，选中 **奶蛙**。如果列表还没刷新，等当前任务完成后完全退出并重新打开应用。
5. 如果桌宠还没有显示，在输入框中输入 `/pet`，或在命令菜单中选择 **Show pet**。再次输入 `/pet` 可以隐藏。

安装后的目录结构如下。注意不要多套一层仓库目录。

```text
~/.codex/pets/milkfrog/
├── pet.json
└── spritesheet.webp
```

### 已经克隆仓库时

在仓库根目录运行下面的命令可以完成文件复制。命令会保留已有的同名目录。复制后按上面第 4、5 步选择并显示奶蛙。

```sh
pets="${CODEX_HOME:-$HOME/.codex}/pets"
mkdir -p "$pets" &&
  mkdir "$pets/milkfrog" &&
  cp milkfrog/pet.json milkfrog/spritesheet.webp "$pets/milkfrog/"
```

## 使用与排查

- **调整大小**　打开 **设置 → Pets → Customize**，调整 **Pet size**。拖动桌宠可以改变位置。
- **找不到奶蛙**　检查两个文件是否直接放在 `pets/milkfrog/` 下，并确认应用版本和工作区允许使用自定义桌宠。参见 [OpenAI 桌宠说明](https://developers.openai.com/codex/pets)。
- **恢复原来的桌宠**　在设置里切回原来的角色即可。要彻底移除奶蛙，再删除 `pets/milkfrog/` 文件夹。

## 从源码重新生成

只安装桌宠可以跳过本节。生成器在本地用 CPU 渲染 3D 模型，直接输出 77 个画格，无需 Blender、显卡或外部图片。

### 准备环境

在 macOS 上安装 [Node.js](https://nodejs.org/) 22.12 或更新版本（含 npm）和支持 C++17 的编译器。若尚未安装 Apple Command Line Tools，先运行 `xcode-select --install` 并完成安装。已安装其他编译器时，可用 `CXX` 指定其可执行文件路径。

在仓库根目录运行以下命令。

```sh
npm ci
npm run build
npm test
```

首次构建或依赖变化时需要 `npm ci`。之后每次改完源码，运行 `npm run build` 即可。构建会先检查图集和预览，通过后覆盖仓库内的 [动画图集](milkfrog/spritesheet.webp) 和 [预览动图](preview/milkfrog.gif)。它不会改动 Codex 已安装的桌宠。

单独运行 `npm test` 可以检查当前成品，无需重新渲染。检查项包括角色 ID、图集尺寸、有效画格、透明区域、边缘留白和 GIF 帧数。编译产物和中间画格在 `build/` 下，可以随时删除。

### 修改外观与动作

主要修改 [src/milkfrog.cpp](src/milkfrog.cpp)。搜索下表中的名称即可定位。坐标的 x 轴向右、y 轴向下、z 轴朝向观察者。

| 想修改的部分 | 在源码中搜索 | 调整方法 |
| --- | --- | --- |
| 睡帽颜色 | `pink`、`hatBand`、`frost` | 依次控制帽身、帽边和毛球。每个颜色用 0–255 的 RGB 值表示 |
| 身体和表情 | `radius()`、`base()` | 调整身体轮廓、眼睛大小和嘴角弧度 |
| 肩膀和腿部过渡 | `arm()`、`foot()`、`join()` | 调整手脚曲线以及与身体衔接处的平滑程度 |
| 饼干和电脑 | `Render::props()` | 调整道具的位置、形状与材质。移动饼干时也要检查 `render()` 里由 `nibble` 控制的手部位置 |
| 动作与视线 | `tracks`、`render()` | 调整关键姿势、移动方向和眼球偏移 |
| 预览内容和播放速度 | [src/build.cjs](src/build.cjs) 中的 `makePreview()` | 修改 `poses` 或 `delay`。GIF 的播放速度只影响预览 |

**示例一，换一顶浅蓝色睡帽。** 在颜色定义中把三项分别改成 `pink{130, 186, 247}`、`hatBand{163, 207, 255}` 和 `frost{220, 239, 255}`，然后运行 `npm run build`，打开 `preview/milkfrog.gif` 查看效果。

**示例二，调整敲键盘时抬手的幅度。** 在 `render()` 里搜索 `16 * lift`，将系数从 `16` 改为 `10`，手就会更贴近键盘。要改变四帧分别取哪个姿势，可修改 `tracks` 的第 7 行（从 0 开始），默认是 `{Type, {2, 5, 8, 11}}`。数字表示一个 25 等分动作周期中的采样位置，可取 0–24。相同的基础姿势可能被多个动作共用，修改后也要检查等待和审阅动作。

### 将新版应用到 Codex

先在仓库里确认预览满意，再把 `milkfrog/` 中的两个文件替换到已安装的同名目录。想保留旧版时，先把旧文件夹备份到 `pets` 目录之外。若之前安装过使用其他目录名的奶蛙，先选中新版，再移走旧目录，避免列表中出现两只同名奶蛙。

要调整列表中的显示名称或介绍，编辑 [milkfrog/pet.json](milkfrog/pet.json) 的 `displayName` 或 `description`。目录名和 `id` 保持为 `milkfrog`。改完配置后只需运行 `npm test` 并复制配置文件。

## 图集布局

Codex V3 使用一张 1536 × 3536 的透明无损 WebP，分为 8 列、17 行，每格 192 × 208 像素。下表的行列号从 0 开始。调整动作时请保留各画格的用途，其余位置保持全透明。

| 行 | 列 | 内容 |
| --- | --- | --- |
| 0 | 0–3、6 | 待机吃饼干，另在第 6 列放置正视姿势 |
| 1–2 | 0–3 | 向右、向左移动 |
| 3–8 | 0–3 | 挥手、跳跃、受挫、等待输入、工作、检查结果 |
| 9–10 | 0–7 | 从正上方开始，顺时针每隔 22.5° 一个注视方向 |
| 11–16 | 0–3 | 向上、向下、右上、左上、右下、左下移动 |

[src/validate.cjs](src/validate.cjs) 中的 `cells()` 定义了有效画格。可直接打开完整图集检查预览 GIF 未展示的动作。

## 许可与办公使用

**个人可以在办公电脑上使用奶蛙。** 无论是上班还是接单，都可以在本人使用的私人或单位电脑上安装、运行、修改和重新生成奶蛙，作为自己的桌宠。无需公开个人修改或在桌面上显示署名。使用单位设备时，请遵守单位的软件管理规定。

| 内容 | 许可 | 分享时的要求 |
| --- | --- | --- |
| [源码](src/) 及编译版本 | [项目自定义 MIT-NC 1.0](LICENSE) | 可以非商业使用、修改和分发。保留版权声明、许可和免责条款，随附完整的 `LICENSE` 即可 |
| [桌宠素材](milkfrog/) 和 [预览动画](preview/) 中可授权的原创内容 | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans) | 仅限非商业分享。署名、附上来源和许可链接，保留相关声明并注明修改。分享改编作品时须按协议要求以相同方式共享 |

个人办公许可不自动涵盖单位统一部署或向他人分发。销售桌宠、集成到商业产品或服务、用于商业推广等用途，须另行取得相应授权。项目自定义 MIT-NC 限制商业使用，标准 MIT 许可不适用。

本项目是非官方二创，仅授权项目方有权许可的内容。原角色和参考作品的权利仍归各自权利人所有。完整条款见 [LICENSE](LICENSE)。

分享原版素材时可参考以下署名，改编后请补充修改说明。

> [Milkfrog（奶蛙）](https://github.com/pinskyrobin/codex-milkfrog) © pinskyrobin · [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)
