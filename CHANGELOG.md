## 0.6.4

- 重新打开面板（先开背包再开乐器）后所有音符都静音：`playAt` 失败时返回的是全 1 句柄
  （18446744073709551615），原先只判 0，于是失败被当成成功，缓存也一直认为样本已加载。
  现在两个返回值都算失败并强制重新加载；另外每次打开面板都清空样本缓存。
- 0.6.3 已修：切窗口（Alt+Tab）后部分按键不响。

## 0.6.3

- 切换窗口（Alt+Tab）后部分按键不再出声：失焦会丢掉按键抬起事件，键被当成一直按着，
  下一次按它就被当成重复输入吃掉了。现在窗口失焦和重新获得焦点时都会清空按键状态。
- `lip.toml` 的 LeviLamina 依赖改成明确区间（`>=26.60.9 <26.61.0`），方便资源中心识别游戏版本。

## 0.6.0

- 进入世界时清空样本缓存：旧的缓存跨世界保留了「已加载」的记录，而声音系统其实已经重建，
  于是新世界里的每一击都指向一个不存在的样本。现在 `ClientJoinLevelEvent` 和引擎未就绪时都会重置。
## 0.5.9

- 配方改成 1.21 格式，unlock 用 AlwaysUnlocked，随包版本 [0,4,0] 一起刷新。
- 鼓类乐器不再被放大到四倍：面板尺寸同时受屏幕宽高约束，并下移到 62% 高度，接近 Java 版位置。
## 0.5.8

- 声音缓存改为同时跟随客户端实例，退出世界再进入后会重新加载样本。
- 配方改用 1.20.50 格式、独立 identifier 并加上 unlock 条件，工作台里应能看到并合成了。
## 0.5.7

- 输入事件改用最高优先级监听，避免其他模组先取消按键/鼠标事件后我们再收不到。
- 声音系统刚重建时不再直接丢弃音符，而是记录状态并照常尝试播放。
## 0.5.6

- 修复退出世界再进入后没有声音：音效样本的「已加载」缓存现在跟随声音系统实例，
  重进世界时会重新加载，并且播放失败会丢弃缓存重试一次。
- 资源包版本升到 0.3.0，让客户端重新读取新增的配方文件（上次改了内容但版本没动，
  游戏可能继续用旧包）。
## 0.5.5

- 七个乐器都加入了合成配方（与原 Java 版的摆放、材料完全一致），在工作台即可制作。
- 荒泷·盛世豪鼓改用原版的两行两列布局：上行 S/K 为「咚」，下行 A/L 为「咔」，
  不再是七列三行的 21 格网格。
- 金贝鼓的两行四列保持原样（上行 A S D F，下行 Q W E R）。
## 0.5.4

- 面板再放大一档（目标宽度 42% → 55%，缩放上限 4 倍），实机上还是偏小。

## 0.5.3

- 默认不再画深色底板：这版客户端的 UI 管线把所有四边形都画成不透明，半透明底板做不到，硬画就会
  遮住世界。底板改成配置项 `showPanel`（默认 false），想要旧观感可以手动打开。
- 面板整体放大（目标宽度从屏幕的 30% 提到 42%，缩放下限 0.75 提到 1.0），五线谱的宽度也跟随缩放，
  之前它用的是未缩放的固定宽度，会从面板右侧溢出去。

## 0.5.2

- 点击落点改用自绘光标的位置：HUD 屏幕下 `MouseInputEvent` 的绝对坐标不跟手，之前按下时用绝对
  坐标覆盖了光标，导致十字准星明明在琴键上却点不响。
- 面板透明度烘进资源包里的 `textures/ui/gi_panel.png`（深色 + alpha 158）：`fillRectangle` 与染色
  三角形在这版客户端都会丢掉 alpha，只有贴图自带的 alpha 才生效。
- 界面尺寸改为按屏幕宽度自适应（目标宽度约屏幕的 30%），不再依赖固定像素，窗口大小不同也和
  Java 版比例一致。

## 0.5.1

- 面板背景改用资源包里的 1x1 白色贴图染色绘制：`fillRectangle` 在这版客户端会丢弃 alpha，改走
  `ui_textured_and_glcolor` 之后 0.62 的透明度才会真正生效，世界能透过面板看见。
- HUD 屏幕上没有系统光标，改成自绘十字光标，并用 `MouseInputEvent` 的 dx/dy 累积位移，
  打开界面后鼠标不再被锁死。
- 界面尺寸收紧到 Java 版比例（键 24、间距 4、谱号 24、边距 10），面板整体上移到屏幕中线略上方。

## 0.5.0

- 演奏界面改成叠加在 HUD 之上绘制，不再压住原版界面：血条、物品栏、准星都还在（和 Java 版一致）。
- 面板打开时鼠标事件被接管，视角不会跟着转，鼠标移动照常指到琴键上。
- 每次按下/松开依旧直接触发采样播放。

## 0.4.5

- 面板真正变成半透明：26.60 的 `fillRectangle` 会忽略 alpha 参数，透明度改由顶点颜色承载，世界终于能透过面板看见。
- 格子与边框同样按透明度绘制，不再是一整块不透明的深色。

## 0.4.4

- 面板背景改为半透明（alpha 0.62），后面的世界能透出来，和 Java 版一样是浮在画面上的。
- 标题居中、键面音名图形按 Java 版的白色 tint 绘制。

# Changelog

## 0.4.3

- 键面上的音名图形（a..g）在包里是白色的，画在白色圆键上等于看不见；现在给它套了深灰色的
  tint，Java 版键面的「音符位置」图形能显示出来了。
- 标题改成居中，和 Java 版的抬头一致。

## 0.4.2

- 键面用 Java 版自带的音名图形（note/label/grid/a..g.png）代替文字，升降号（C#、Bb）没有图形时
  仍显示字母。

## 0.4.1

- 界面改成 Java 版的排布：三行八度、每行七个音，谱号竖排在每行左侧（上 treble、中 alto、
  下 bass），谱线按行铺开，不再把三列横过来画。
- 琴键加大到 30x30、间距 6，键内音名在上、键盘字母在下，和原版键面的层次一致。

## 0.4.0

- 不再由模组自己去注册/复制资源包：LeviLamina 启动时会把 `<mod>/resource_packs` 与
  `<mod>/behavior_packs` 当成包来源并自动入栈（这是 TACZ 的做法）。之前那套
  `addCustomResourcePackPath` + 往玩家目录复制，等于把同一个包登记了多次，反而让引擎
  用不上模组目录里那份。
- 因此不再需要手动在世界上启用资源包/行为包，也不会再写存档的包列表。

## 0.3.3

- 长按不再重复播放：Windows 在按住按键时会持续发送 key-down，之前每收到一次就重播一遍采样；
  现在按位图过滤重复事件，一次按下只响一次。
- 键位间距调开（键 27×27、间距 6），谱号按原图比例居中显示，不再被横向压扁。
- `autoEnableInWorlds` 默认改为 false：包只注册进资源包仓库并复制到 profile 目录，不再改存档的
  包列表；需要自动启用时把它设回 true。

## 0.3.2

- 行为包和资源包现在会真正生效：mod 启动时把两个包注册进资源包仓库，并把它们追加到每个存档的
  `world_resource_packs.json` / `world_behavior_packs.json`（已有条目原样保留）。不需要再手动
  在游戏里启用，物品图标和界面贴图因此才会出现。配置项 `autoEnableInWorlds` 可以关掉。
- 长音改回 Java 版的行为：一次按键只播一个采样，不循环；松开按键不会截断，让余音自然衰减。
  之前按住 260 毫秒会重启一个循环采样，听起来像音符一直在重来。

## 0.3.1

- 长按有长音了：按下先播一次采样，按住超过 260 ms 转成循环播放（`SoundSystemBase::playAt` 的
  `loopCount`），松开立刻停（`SoundSystemBase::stop`）——和 Java 版按住不放的效果一致。
  走的是 `loadFromMemory` + `playAt`，和 TACZ-Bedrock 同一套接口。
- 界面按 Java 版重排：每列顶部一个谱号（低音/中音/高音，按列的八度排），谱线背景在键下面，
  琴键改成正 30×30 的方块，边距收紧，面板随乐器行数伸缩。

## 0.3.0

- 界面改用 Java 版的美术：把上游 `textures/gui/genshinstrument` 的 53 张贴图打进资源包，
  每列的谱线背景用 `background/staff.png`，每个琴键用对应乐器的 `note/note/{released,hovered,pressed}.png`，
  按下/悬停会换图；贴图缺失时仍用原来的矩形兜底。
- 物品沿用 0.2.9 的 1.21.80 写法。

## 0.2.9

- 物品图标按 1.21.80 的写法：`minecraft:icon` 改为 `{"textures": {"default": ...}}`，
  `format_version` 提到 `1.21.80`，`menu_category` 改为 `equipment`（和 TACZ-Bedrock 的物品一致）。
- 物品名交给语言文件：`minecraft:display_name` 用 `item.genshin:<id>.name`，中英文由 RP 的
  `texts/*.lang` 决定，不再硬编码英文。
- 背包里每个物品只对应一种琴（0.2.8 已删掉 Tab 切换）。

## 0.2.8

- 资源包真正落地：除了留在 mod 目录，现在还会复制到每个存档 profile 的
  `development_resource_packs` 与 `resource_packs`（行为包一直是这样做的）。之前只复制了行为包，
  所以服务端的 Pack Stack 里只有 Behaviour、没有 Resources，物品贴图自然不出现。
- 取消 Tab 切换乐器：一个物品只对应一种琴，开什么完全由右键的那个物品决定；页脚与标题里的
  Tab 提示一并删掉。

## 0.2.7

- 音效不再依赖资源包：`playFromMemory` 把 ogg 字节直接交给 `SoundEngine`（TACZ-Bedrock 的做法），
  读的是 `<mod>/resource_packs/genshin_instruments/sounds/genshin/**/*.ogg`，字节按路径缓存并常驻
  （引擎在返回后仍会流式读取）。事件通道（`playUI`）保留为兜底，只有字节读不到时才走。
- 日志会写明走的是哪条路：`note ... (memory)` 或 `note ... (event fallback)`。

## 0.2.6

- **删掉键盘打开**：`V` / `B` 两个快捷键整个移除，界面只能靠右键乐器物品打开
  （`Config.h` 里的 `enableKeybind` / `openKey` / `enableCycleKey` / `cycleKey` 一并删除）。
- **修 UI 不再出现**：`install()` 以前在启用阶段就读本地化服务
  （`getI18n().getCurrentLanguage()->getFullLanguageCode()`），那时语言表还是空的，空指针
  直接把 install() 打断——三个场景钩子和四个渲染/输入监听器一个都没装上，于是右键只弹出
  一个空的对话框。现在语言在 `open()` 里解析（那时客户端已就绪），install 只装监听器。
- **物品回来了**：行为包仍复制到每个 profile 的 `development_behavior_packs`（物品注册靠它），
  资源包继续待在 `<mod>/resource_packs/` 让 LeviLamina 自己扫描。
- 新增 `[gi] install: begin` / `install: listeners = N` / `open: language = zh|en` 日志，
  下一步能直接看出是没装监听器还是没画。

## 0.2.5

- **找到真正的原因**：LeviLamina 启动时会扫描每个 mod 目录下的
  `resource_packs/<pack>` 与 `behavior_packs/<pack>`（TACZ-Bedrock 的 `xmake.lua` 就是
  这么打的包，日志里也显示为 `@ ./mods/tacz/resource_packs/tacz_rp`）。我们之前把包塞在
  `packs/RP/...`、再靠自己复制到 profile、再往包栈里注入，全都绕过了这个约定。
- 打包布局改为 `<mod dir>/resource_packs/genshin_instruments` 与
  `<mod dir>/behavior_packs/genshin_instruments`（`xmake.lua` 的 `after_build`）。
- `ResourcePacks.cpp` 不再复制文件、不再写世界、不再挂钩子，只打印它看到了哪两个包。
  模组加载不再有任何原生栈操作，0.2.3 崩溃的原因也随之消失。

## 0.2.4

- **撤掉全部资源包栈注入**（`composeFullStack` / `_composeFullStack` 两个钩子都删除）。
  0.2.3 的 `_composeFullStack` 钩子会让游戏在启动阶段崩溃，模组根本加载不起来；这条路
  彻底放弃。
- 不再复制资源包，也不再写任何世界文件。模组只把**行为包**放到开发包目录，用来注册
  七个乐器物品——这是唯一还需要原生包的地方。
- 物品图标与演奏音效改由模组自己实现（参考 TACZ-Bedrock 的做法），不再依赖
  `item_texture.json` 与 `sound_definitions.json`。

## 0.2.3

- 不再改世界文件：删除往 `world_resource_packs.json` / `world_behavior_packs.json` 里追加
  条目的逻辑（其它 LeviLamina 模组都不这么干）。资源包只出现在玩家自己的
  `resource_packs/` 与 `development_resource_packs/` 目录里。
- 新增 `ResourcePackManager::_composeFullStack` 钩子：在引擎重建完自己的栈之后，把我们的
  资源包直接插到 `mGlobalStack` 与 `mLevelStack` 的头部（若已在头部则不动），并记录
  `packs: global stack A -> B, head is ...` / `packs: level stack A -> B, ...`。
  之前只改 `composeFullStack` 的输出（临时栈），引擎真正加载的其实是这两个成员栈。
- 0.2.2 的日志已经证明：包内容可读（`the pack serves its item textures` /
  `its sound definitions` 都是真），包也确实进到了 `composeFullStack` 的输出栈顶，
  但 `PackSettings` 为 null —— 引擎按「未启用」处理。

## 0.2.2

修掉 0.2.0/0.2.1 里让 pin 永远回滚的校验 bug（这是「还是没材质没声音」的直接原因）：

- 校验原来要求「重建后条目数 = 保留数 + 1」，但 `PackStack::add()` 对某些包会一次追加
  不止一个条目（实测 `kept 63, rebuilt 65`），于是每次都判定失败并回滚，资源包从未真正
  落到 stack[0]。
- 现在只断言「栈非空且栈顶就是我们的包」；`hasResource` 的两条诊断也移到 pin 之前，
  这样即使 pin 失败也能看出包内容是否可读；另加两条日志：`packs: resolved the pack
  settings` / `packs: no pack settings`，以及 `after add() the top entry is ...`。

## 0.2.1

排查用：pin 成功后直接问资源包自己有没有那两个文件。

- 新增日志 `packs: the pack serves its item textures` / `packs: the pack does NOT serve its
  item textures`，以及同样一条针对 `sounds/sound_definitions.json` 的记录
  （`ResourcePack::hasResource`）。若两条都是 "does NOT"，说明包内容本身没被识别
  （路径/打包问题）；若都是 "serves"，说明包内容没问题，问题在资源图集加载时序。

## 0.2.0

把资源包按「最高优先级」重建进客户端包栈（不再写全局资源包列表）：

- 照 `sh-ayu/JavaChat` 的 `PackPinner` 做法重写：`composeFullStack` 跑完后，把原有条目
  按指针记下（`PackInstance` 的 PackReport 拷贝是 MCNAPI，不能复制），清空栈，先 `add`
  我们的资源包，再逐条 `add` 回去，使它在 stack[0]；数量不符就整体回滚。
- 关键修复：`PackInstance` 现在带上仓库解析出的 `PackSettings*`
  （`repo.getPackSettingsFactory().getPackSettings(manifest, nullopt)`）。之前传 `nullptr`，
  包虽然在栈上却没有设置，被当作未启用。
- 移除 `minecraftpe/global_resource_packs.json` 的写入（用户要求不再使用全局资源包），
  只保留每个存档的 `world_resource_packs.json` / `world_behavior_packs.json`。
- 日志：`packs: pinned the resource pack at stack[0] (N entries)` /
  `packs: could not pin ...`。
- 语言：`getI18n()` 只在 `install()` 里读一次并缓存（`install: language = zh|en`），
  渲染路径不再调用本地化服务，避免在绘制线程里访问未就绪的 I18n。

## 0.1.9

资源包挂到客户端真正使用的包栈上：

- hook 从 `ResourcePackManager::_composeFullStack`（只填管理器自己的缓存）换成
  `composeFullStack(output, globalStack, levelStack)` —— 这才是客户端渲染时用的栈。
  origin 跑完后，如果栈里还没有我们的资源包，就用 `getResourcePackSatisfiesPackId`
  取出来 `output.add(PackInstance{pack, -1, false, nullptr}, ...)` 追加进去，并按
  shared_ptr 判重，避免重复添加。只在客户端执行（`getClientInstance()` 存在时）。
  参考 `sh-ayu/JavaChat` 的 `PackPinner`：它也是用同一套 `composeFullStack` + `add`
  把自带的 UI 资源包钉进栈，说明这是 26.60 上让自带资源包生效的可行路径。
- 保留 0.1.8 的全局资源包写入（`minecraftpe/global_resource_packs.json`）与
  每个存档的 `world_resource_packs.json` / `world_behavior_packs.json`。
- 日志新增 `packs: stack hook installed|failed` 与
  `packs: applied the resource pack to the client stack (N entries)`。

## 0.1.8

资源包走「全局资源包」，语言改用游戏真实语言：

- 参照官方 LeviLauncher 装内置资源包的做法：资源包复制到 `com.mojang\resource_packs`，并把
  `{pack_id, version}` 追加进 `com.mojang\minecraftpe\global_resource_packs.json`。
  客户端对**所有**世界（含服务器世界）都会应用全局资源包，材质与 `sound_definitions.json`
  里的音效事件因此才会存在 —— 之前只写世界设置，服务器世界与新建世界都拿不到。
- 语言改用 `getI18n().getCurrentLanguage()->getFullLanguageCode()`，即游戏内实际选择的语言，
  而不是系统区域设置；`zh*` 显示中文，其它语言英文。

## 0.1.7

界面语言跟随游戏语言，并把资源包真正写进世界设置：

- 界面文字按游戏 locale 选择：`zh*` 显示中文，其余语言一律英文（不再中英混排）；
  物品名仍由资源包的 `texts/zh_CN.lang` / `texts/en_US.lang` 决定，其它语言回落到英文。
- 启动时把资源包与行为包写入每个存档的 `world_resource_packs.json` /
  `world_behavior_packs.json`（保留存档里已有的其它包）。之前只把包放到磁盘上，
  而客户端只应用世界设置里列出的包，所以物品图标与音效事件一直不存在 ——
  这是「没有材质、没有声音」的最后一个缺口。
- 页脚回到单行，面板高度随之收紧。

## 0.1.6

中英双语 / bilingual:

- README 重写为中文 + English 两段，配置表、协议表、构建与安装步骤逐条对应。
- 物品名走资源包的 `texts/zh_CN.lang` 与 `texts/en_US.lang`，中文客户端显示中文名，
  其它语言回落到行为包里的英文名；资源包/行为包的名称与描述也各有一份。
- 界面改成双语：标题下显示乐器中文名，底部同时给出中文与英文的操作提示。
- 乐器表新增中文名（`InstrumentDef::nameZh`）。
- 资源包/行为包版本升到 0.2.0（内容新增了 lang 文件），记得同步删除旧的开发包缓存。

## 0.1.5

资源包与声音的第二轮修复：

- 之前只把包复制到 `Users\Shared\games\com.mojang\development_*`，但游戏客户端实际读取的是
  `Users\<xuid>\games\com.mojang`。现在会枚举 `Users` 下的每个 profile，把资源包/行为包同时放进
  `resource_packs`、`development_resource_packs`（行为包的对应两个目录亦然）。
- 声音默认改回本机播放（`playLocally = true`，零延迟），服务端转发的「包括自己」默认关闭
  （`relayToSelf = false`），避免双声；两个开关都可以在 `config.json` 里改。
- 诊断日志增加包目录路径、仓库是否认识本资源包，以及每个音符的播放/转发记录（都以 `[gi]` 开头）。

## 0.1.4

声音与贴图：资源包现在真的会被游戏加载。

- 之前只把包注册进包仓库（`addCustomResourcePackPath`），但没有触发重扫，也没有让游戏认为它该被启用，
  所以游戏里既没有物品图标（紫黑格），`playUI` 请求的音效事件也不存在 —— 按键被吞、没有声。
  现在启动时把 `packs/RP` 与 `packs/BP` 复制到游戏自己的开发包目录（`development_resource_packs` /
  `development_behavior_packs`）并调用 `refreshPacks()`，开发包对所有世界默认启用。
- 发声改成走服务端 `PlaySoundPacket`，并且**默认也发回给演奏者本人**（`relayToSelf`），
  这条是原版通路，客户端一定会播；本地 `playUI` 保留为可选（`playLocally`，默认关，避免双声）。
- 界面按 Java 版补充：每个键显示音名（三列七行是 C..B，Djem Djem Drum 用它的 `NOTE_LAYOUT`），
  非打击乐器的网格后面叠了五线谱横线。

## 0.1.3

按 Java 版对齐不同乐器的琴键布局，Djem Djem Drum 不再是三列七行。

- Djem Djem Drum 改成 Java 版的两行四键：上排 `A S D F`、下排 `Q W E R`，八个格子一一对应它的八个采样，
  不再像三列七行那样把采样循环升八度（之前日志里 `pitch 2.000` 就是这个问题）。
- 网格尺寸改为按乐器定义（`InstrumentDef::rows/cols/rowMajor`），面板宽高随之按乐器计算，
  以后要加夜风号的两列布局、或者恢复鼓面专用界面都有地方落。
- 服务端与网络包对 `cell` 的校验改成按乐器格子数判断。

## 0.1.2

实机反馈「没有界面、没有声音」，这一版先加诊断日志定位，不改变功能。

- 客户端：记录每次按键的 keyCode、打开界面时每道门禁的结果（当前屏幕名、`createCommonDialogInfoScreen` 是否返回空）、
  `UIScene::$render` 钩子是否命中我们的场景、`BeforeUIRenderEvent` 是否与场景视图匹配、面板是否真的开始绘制。
- 发声：记录 `playUI` 请求的事件名、音量、音高与返回的 handle（0 表示引擎没有起播）。
- 服务端：记录握手（`hello`）、物品右键（是否因为客户端未握手而被跳过）、以及下发的打开/音符请求。
- 日志全部带 `[gi]` 前缀，过滤 `genshin-instruments` 即可。

## 0.1.1

修复 LeviLauncher 导入时报「manifest.json 无效或缺少必要字段」。

- 发布包的 zip 里，模组自己的 `manifest.json` 现在写在最前面。此前 `zip -r` 把
  `packs/RP/genshin_instruments/manifest.json` 排在前面，启动器会把资源包清单当成模组清单读取。
- 构建产物里的模组版本不再是 `0.0.0`：release 用 tag 去掉 `v` 作为 `MOD_VERSION`。

## 0.1.0

首个可运行的 Bedrock / LeviLamina 移植版。

### 新增

- 7 种乐器：风物之诗琴、镜花之琴、老旧的诗琴、荒泷盛世豪鼓、晚风圆号、悠可琴、金贝鼓。
- 原生 2D 乐器界面：3 列 × 7 行网格，底部为 C，向上到 B；`Z X C V B N M` / `A S D F G H J` /
  `Q W E R T Y U` 三列键位，与 Java 版 `keyMap` 一致。
- 鼠标点按与按住拖动滑奏（glissando），`Shift` / `Alt` 实时升降半音，`Tab` 切换乐器，`Esc` 关闭。
- 本机零延迟播放（`SoundEngine::playUI`）；`relayToNearby` 打开时由服务端用原版
  `PlaySoundPacket` 把音符转给半径内的其他玩家，原版客户端也能听到。
- 资源包（193 段采样 + 物品图标）在构建时从上游 Java 仓库生成并注入客户端资源栈；
  行为包只负责注册 7 个物品，`V` / `B` 键路径完全不需要行为包。
- `config/config.json` 可改开键、切换键、默认乐器、音量、同步半径、移调等。

### 已知限制

- 未移植：Nightwind Horn 长按持续音、鼓类专用界面、MIDI 输入、多人共享同一界面、
  `ACCURATE_NOTES` 音准修正、第三人称手持模型。
- 音频与图标为上游 GPL-3.0 素材，构建时下载，不随仓库分发。
