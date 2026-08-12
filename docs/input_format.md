# HeatSolver 输入数据格式

## 1. 范围与文件组成

本格式用于描述三维热传导问题的几何、材料和边界条件。当前阶段只定义数据，不构造 MFEM 网格，不创建有限元空间，不装配矩阵，也不求解温度。

```text
data/single_wedge/
├── vertices.csv
├── elements.csv
├── materials.csv
├── boundary_faces.csv
└── boundary_conditions.csv
```

CSV 第一行为表头；逗号分隔；未使用的条件字段必须留空，不能用 `0`、`NaN` 或 `null` 代替。所有物理量统一使用 SI 单位。

## 2. 数据对象关系

| 引用方 | 引用字段 | 被引用对象 | 作用 |
|---|---|---|---|
| `WedgeElement` | `v0_id`～`v5_id` | `Vertex` | 确定单元的 6 个局部顶点 |
| `WedgeElement` | `material_id` | `Material` | 获取该单元的材料参数 |
| `BoundaryFace` | `v0_id`～`v3_id` | `Vertex` | 确定边界面的几何位置 |
| `BoundaryFace` | `boundary_condition_id` | `BoundaryCondition` | 获取边界条件类型和参数 |

所有被引用的外部 ID 必须在对应文件中存在，否则属于悬空引用。

## 3. 文件字段定义

### 3.1 `vertices.csv`

每行表示一个三维顶点。

| 字段 | 类型 | 单位 | 含义与约束 |
|---|---|---|---|
| `vertex_id` | 正整数 | — | 顶点外部 ID，在本文件内唯一 |
| `x` | `float64` | m | 全局坐标，必须为有限数值 |
| `y` | `float64` | m | 全局坐标，必须为有限数值 |
| `z` | `float64` | m | 全局坐标，必须为有限数值 |

### 3.2 `elements.csv`

每行表示一个六节点线性三棱柱体单元。

| 字段 | 类型 | 单位 | 含义与约束 |
|---|---|---|---|
| `element_id` | 正整数 | — | 单元外部 ID，在本文件内唯一 |
| `element_type` | 枚举 | — | 当前只能为 `wedge6` |
| `v0_id`～`v5_id` | 正整数 | — | 按第 5 节局部顺序引用 6 个不同的 `vertex_id` |
| `material_id` | 正整数 | — | 引用 `materials.csv` 中的材料 |

### 3.3 `materials.csv`

每行表示一种各向同性材料。

| 字段 | 类型 | 单位 | 含义与约束 |
|---|---|---|---|
| `material_id` | 正整数 | — | 材料外部 ID，在本文件内唯一 |
| `thermal_conductivity` | `float64` | W/(m·K) | 热导率 $k>0$ |
| `density` | `float64` | kg/m³ | 密度 $\rho>0$ |
| `specific_heat_capacity` | `float64` | J/(kg·K) | 定压比热容 $c_p>0$ |

最小案例为稳态问题，只使用 $k$；$\rho$ 和 $c_p$ 为后续瞬态问题保留，但仍必须提供合法值。

### 3.4 `boundary_faces.csv`

每行表示一个边界面。

| 字段 | 类型 | 单位 | 含义与约束 |
|---|---|---|---|
| `boundary_face_id` | 正整数 | — | 边界面外部 ID，在本文件内唯一 |
| `face_type` | 枚举 | — | `triangle3` 或 `quadrilateral4` |
| `v0_id`～`v2_id` | 正整数 | — | 面的前三个顶点，引用 `vertex_id` |
| `v3_id` | 正整数或空 | — | 四边形必须填写；三角形必须留空 |
| `boundary_condition_id` | 正整数 | — | 引用 `boundary_conditions.csv` |

三角形必须包含 3 个不同顶点，四边形必须包含 4 个不同顶点。四边形顶点沿面边界循环排列，不能形成交叉边。当前阶段检查面的顶点集合，面朝向留到阶段 3 验证。

### 3.5 `boundary_conditions.csv`

每行表示一组可由多个边界面共享的边界条件。

| 字段 | 类型 | 单位 | 含义 |
|---|---|---|---|
| `boundary_condition_id` | 正整数 | — | 边界条件外部 ID，在本文件内唯一 |
| `type` | 枚举 | — | `dirichlet`、`neumann` 或 `robin` |
| `prescribed_temperature` | `float64` 或空 | K | Dirichlet 给定温度 $\bar T$ |
| `outward_heat_flux` | `float64` 或空 | W/m² | Neumann 向外法向热流密度 $\bar q$ |
| `heat_transfer_coefficient` | `float64` 或空 | W/(m²·K) | Robin 换热系数 $h\geq0$ |
| `ambient_temperature` | `float64` 或空 | K | Robin 环境温度 $T_\infty$ |

不同类型的字段组合为：

| `type` | 必填字段 | 其余物理参数字段 |
|---|---|---|
| `dirichlet` | `prescribed_temperature` | 留空 |
| `neumann` | `outward_heat_flux` | 留空 |
| `robin` | `heat_transfer_coefficient`、`ambient_temperature` | 留空 |

Neumann 条件采用“向外为正”：

$$
\bar q=-k\nabla T\cdot\mathbf n.
$$

因此 $\bar q>0$ 表示热量流出计算域，$\bar q<0$ 表示热量流入，$\bar q=0$ 表示绝热。

Robin 条件采用：

$$
-k\nabla T\cdot\mathbf n=h(T-T_\infty).
$$

$T_\infty$ 是外界环境温度，不是初始温度 $T_0$。

## 4. 编号和内部索引规则

- 顶点、单元、材料、边界面、边界条件分别在各自文件内 ID 唯一，不要求跨文件全局唯一。
- 外部 ID 从 1 开始，允许不连续；数据行不要求按 ID 排序。
- 程序读入后，为每类对象分别建立 `external_id -> internal_index` 映射。
- 内部下标从 0 开始且连续，只用于数组访问。
- 重复 ID、非正 ID和悬空引用均为输入错误，不能静默覆盖或忽略。

外部 ID 是稳定的对象标识，不是存储位置。若外部 ID 为 `1, 100, 1000000`，直接作为数组下标会造成越界或大量空位置；显式映射只需把三个 ID 映射到连续下标 `0, 1, 2`。

## 5. 三棱柱局部顶点顺序

`wedge6` 固定采用：

```text
底面三角形：v0, v1, v2
顶面三角形：v3, v4, v5
对应连接边：v0-v3、v1-v4、v2-v5
```

参考坐标为：

| 局部顶点 | $(\xi,\eta,\zeta)$ |
|---|---|
| `v0` | $(0,0,0)$ |
| `v1` | $(1,0,0)$ |
| `v2` | $(0,1,0)$ |
| `v3` | $(0,0,1)$ |
| `v4` | $(1,0,1)$ |
| `v5` | $(0,1,1)$ |

由此得到五个面的局部顶点集合：

| 面 | 顶点 |
|---|---|
| 底面三角形 | `v0, v1, v2` |
| 顶面三角形 | `v3, v4, v5` |
| 侧面 1 | `v0, v1, v4, v3` |
| 侧面 2 | `v1, v2, v5, v4` |
| 侧面 3 | `v2, v0, v3, v5` |

相同的 6 个坐标采用不同顺序可能形成扭转、退化或反向单元。阶段 3 还需对照 MFEM 的三棱柱顺序，并检查积分点处 $\det\mathbf J>0$。

### 5.1 MFEM 三棱柱对应关系与外向面顺序

MFEM 参考三棱柱的局部顶点为 `0=(0,0,0)`、`1=(1,0,0)`、
`2=(0,1,0)`、`3=(0,0,1)`、`4=(1,0,1)`、`5=(0,1,1)`。这与本格式的
`v0`～`v5` 完全一致；构造 MFEM 体单元时必须原样传递：

```text
输入位置：v0 v1 v2 v3 v4 v5
MFEM位置： 0  1  2  3  4  5
```

MFEM 的五个外向面顶点顺序为：

| 面 | 类型 | MFEM 外向局部顺序 |
|---|---|---|
| 底面 | `triangle3` | `v0,v2,v1` |
| 顶面 | `triangle3` | `v3,v4,v5` |
| 侧面 1 | `quadrilateral4` | `v0,v1,v4,v3` |
| 侧面 2 | `quadrilateral4` | `v1,v2,v5,v4` |
| 侧面 3 | `quadrilateral4` | `v2,v0,v3,v5` |

CSV 边界面用于按“类型 + 无序顶点集合”匹配物理面；写入 MFEM 时必须改用上表
的外向顺序。例如底面 CSV 的 `v0,v1,v2`（`1,2,3`）写入 MFEM 时为
`v0,v2,v1`（`1,3,2`）。代码中的 `WedgeTopology` 模块是这一映射的唯一来源。

## 6. 最小单三棱柱案例

### 6.1 对象数量

| 对象 | 数量 |
|---|---:|
| 顶点 | 6 |
| `wedge6` 体单元 | 1 |
| 材料 | 1 |
| 边界面 | 5 |
| Robin 边界条件 | 1 |

底面位于 $z=0$，顶面位于 $z=1$。单元 `1` 按顺序引用顶点 `1,2,3,4,5,6`，并引用材料 `1`。五个边界面全部引用 Robin 条件 `1`。

### 6.2 五个面的实际顶点

| `boundary_face_id` | 类型 | 顶点 ID 集合 | 对应单元局部面 |
|---:|---|---|---|
| 1 | `triangle3` | `{1,2,3}` | `v0,v1,v2` |
| 2 | `triangle3` | `{4,5,6}` | `v3,v4,v5` |
| 3 | `quadrilateral4` | `{1,2,5,4}` | `v0,v1,v4,v3` |
| 4 | `quadrilateral4` | `{2,3,6,5}` | `v1,v2,v5,v4` |
| 5 | `quadrilateral4` | `{3,1,4,6}` | `v2,v0,v3,v5` |

检查结果：所有面只引用顶点 `1`～`6`；两个三角形各有 3 个顶点；三个四边形各有 4 个顶点；按“面类型 + 无序顶点集合”比较不存在重复面；五个面正好覆盖该三棱柱的全部外表面。CSV 中的顶点顺序不用于判定面朝向；匹配到所属单元后，程序使用第 5.1 节的 MFEM 外向顺序。

案例参数为：

- 材料：$k=10\ \mathrm{W/(m\cdot K)}$，$\rho=1000\ \mathrm{kg/m^3}$，$c_p=1000\ \mathrm{J/(kg\cdot K)}$；
- Robin 条件：$h=10\ \mathrm{W/(m^2\cdot K)}$，$T_\infty=293.15\ \mathrm K$。

## 7. 输入一致性检查清单

发现错误时应报告文件名、字段、外部 ID 和行号，并拒绝构造数据模型。

### 7.1 顶点

- `vertex_id` 为正整数且无重复；
- `x,y,z` 均为有限数值；
- 当前格式不允许不同 ID 具有完全相同的三维坐标，发现时报告重合顶点错误。

### 7.2 单元

- `element_id` 无重复，`element_type=wedge6`；
- 正好填写 6 个互不相同的顶点 ID，且全部存在；
- `material_id` 存在；
- 底面和顶面三角形面积非零，单元体积非零；
- 阶段 3 在构造网格时进一步检查单元方向及积分点处的 Jacobian，排除扭转、反向和其他退化情况。

### 7.3 材料

- `material_id` 无重复；
- $k$、$\rho$、$c_p$ 均为有限正数；
- 所有输入使用第 3 节规定的 SI 单位，不在程序中猜测或混用单位。

### 7.4 边界条件与边界面

- `boundary_condition_id` 和 `boundary_face_id` 分别无重复；
- `type`、`face_type` 只能取规定枚举值；
- `triangle3` 恰有 3 个不同顶点，`v3_id` 留空；`quadrilateral4` 恰有 4 个不同顶点；
- 面引用的顶点 ID 和边界条件 ID 全部存在；
- Robin 同时提供有限的 $h$ 和 $T_\infty$，且 $h\geq0$；
- Dirichlet 提供有限的 $\bar T$；
- Neumann 提供有限的 $\bar q$，并遵守“向外为正”的符号约定；
- 与当前边界类型无关的参数字段必须留空；
- 以“面类型 + 无序顶点 ID 集合”为键检查重复面；
- 从每个体单元生成五个局部面，并以“面类型 + 排序后的内部顶点下标”为键统计出现次数：一次为外表面，两次为内部面，超过两次为非流形错误；
- 每条边界面必须匹配某个出现一次的真实外表面，不能匹配内部面，且所有外表面都必须恰好有一条边界面记录；
- 匹配成功后，边界元素使用所属体单元在第 5.1 节规定的 MFEM 外向顶点顺序。

### 7.5 MFEM 网格构造与方向检查

输入一致性检查通过后，程序构造三维 MFEM 网格：顶点使用从 0 开始的内部
下标，体单元使用连续的材料 domain attribute，边界单元使用连续的边界
attribute 以及第 5.1 节规定的外向顺序。稀疏外部 ID 不直接传给 MFEM。

程序在 finalize 前先建立拓扑并以 `fix_it=false` 检查体单元和边界单元方向，
随后调用 `FinalizeMesh(0, false)`，并再次调用
`CheckElementOrientation(false)` 和 `CheckBdrElementOrientation(false)`。任一检查
返回非零即拒绝输入，不允许自动调整体单元或边界单元的顶点顺序。

### 7.6 Jacobian 与体积检查

方向检查后，程序对每个 wedge 获取 MFEM `ElementTransformation`，在棱柱
积分规则的所有选定积分点调用 `SetIntPoint()`，并用 `Jacobian().Det()` 记录
最小有符号 Jacobian 行列式。积分阶数默认为 4，且不低于
`2*ElementTransformation::OrderJ()`。另外使用 `Mesh::GetElementVolume()` 检查
单元体积。

容差统一由 `GeometryValidationOptions` 定义。单元特征长度取六个顶点间的
最大距离 $h$，Jacobian 和体积阈值分别为
`relativeJacobianTolerance*h^3` 和 `relativeVolumeTolerance*h^3`，默认相对值均为
`1e-12`。最小 `det(J)` 小于负阈值表示反向或扭曲；处于正负阈值之间表示
退化或接近退化；体积不大于体积阈值也视为退化。任意 NaN/Inf 均为非法几何。

MFEM 的 `Weight()` 在三维方阵变换中不能保留 Jacobian 符号，因此不能用它
判断翻转；符号判断只使用 `Jacobian().Det()`。

## 8. 后续扩展（仅预留，不实现）

以下对象不属于 `single_wedge` 最小稳态案例，当前阶段不解析，也不参与求解。

### 8.1 体热源 `body_heat_sources.csv`

| 字段 | 单位 | 职责 |
|---|---|---|
| `heat_source_id` | — | 体热源外部唯一 ID |
| `volumetric_heat_source` | W/m³ | 体积热源 $Q$ |
| `scope_type` | — | `all`、`material` 或 `element` |
| `target_id` | — | `material` 时引用 `material_id`；`element` 时引用 `element_id`；`all` 时留空 |

### 8.2 初始条件 `initial_conditions.csv`

| 字段 | 单位 | 职责 |
|---|---|---|
| `initial_condition_id` | — | 初始条件外部唯一 ID |
| `initial_temperature` | K | 初始温度 $T_0$ |
| `scope_type` | — | `all`、`material`、`element` 或 `vertex` |
| `target_id` | — | 按 `scope_type` 引用对应的材料、单元或顶点 ID；`all` 时留空 |

$T_0$ 描述瞬态计算开始时计算域内的温度；$T_\infty$ 描述 Robin 边界外部环境温度，二者不能混用。

### 8.3 时间配置 `time_config.csv`

| 字段 | 单位 | 职责 |
|---|---|---|
| `time_config_id` | — | 时间配置外部唯一 ID |
| `start_time` | s | 起始时刻 |
| `end_time` | s | 终止时刻，必须大于起始时刻 |
| `time_step` | s | 时间步长，必须为正数 |
| `scheme` | — | 预留 `forward_euler`、`backward_euler`、`crank_nicolson` |
| `output_interval` | s | 温度结果输出时间间隔，必须为正数 |

时间配置是全局对象，一条记录作用于整个计算域，不通过材料或单元 ID 指定范围。本阶段只保留字段职责，不实现任何时间推进公式或逻辑。
