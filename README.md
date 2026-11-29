# J.A.R.V.I.S.
### **Judgement and Adaptive Reasoning Virtual Intelligence System**
*Personal Decision & Burnout Prevention Intelligence Engine*

---

![J.A.R.V.I.S. GUI Dashboard](data/gui_preview.png)

---

## 🎯 The Real Problem JARVIS Solves

Students and engineers don't struggle because they lack to-do list apps; they struggle because of **decision paralysis, cognitive overload, and burnout**:
1. **Decision Fatigue:** When staring at 10+ pending tasks with competing deadlines, which one should you start right now?
2. **Burnout & Energy Mismatches:** Trying to tackle an intense, high-energy academic task when exhausted or stressed leads to frustration and low quality work.
3. **Capacity Blindness:** Committing to 6 hours of work in a 2-hour free block.
4. **Dependency Bottlenecks:** Starting a task before its prerequisites are completed or getting stuck in dependency loops.

**JARVIS solves this deterministically** without black-box AI. It computes a transparent, multi-factor decision score considering **deadlines, cognitive energy, available time, device battery, and prerequisite dependencies**.

---

## 🎨 Dual User Interface: Raylib GUI + Terminal TUI

JARVIS features a **hardware-accelerated sci-fi GUI** built using **Raylib 6.2**, alongside a fallback **Human-Centric Terminal User Interface**:

### ⚡ Raylib GUI Features
* **Decision HUD (Tab 0):** Hero card displaying the #1 Optimal Action with priority pills, risk level, decision score (0-100), empathy rationale, 6-factor evaluation matrix, and runner-up alternatives.
* **Live Biometrics Sidebar:** Drag-and-drop sliders for Cognitive Energy (%), Stress (%), Focus Minutes, and Battery level that recompute recommendations live on every frame.
* **Workload Capacity Gauge:** Visual progress bar highlighting normal vs overloaded schedule ratios.
* **Task Management Hub (Tab 1):** Full interactive inventory with inline task creation modal, category & priority selector chips, complete toggle, and deletion.
* **What-If Scenario Simulator (Tab 2):** Real-time counterfactual exploration:
  1. *Rest & Recovery:* Hypothetical stamina restoration.
  2. *Deadline Postponement:* Simulates delaying task deadlines to relieve crunch.
  3. *Sprint Completion:* Models completing a task first and identifies follow-up steps.
* **Bottleneck & Deadlock Detector (Tab 3):** Identifies circular dependency deadlocks and prerequisite blockers.
* **Decision Audit Log (Tab 4):** Persistent historical decision trail with timestamps and risk ratings.

---

## 🏗️ Clean 2-File Architecture

The entire codebase is structured into **exactly two core files** — one header (`.hpp`) and one implementation (`.cpp`), keeping the architecture clean and simple to explain during viva/interviews:

```
JARVIS/
├── CMakeLists.txt        # Automated build configuration (finds Raylib & system frameworks)
├── README.md             # Project overview & documentation
├── data/                 # Persistent storage
│   ├── tasks.csv         # Task records with dependencies & categories
│   ├── history.csv       # Past decision audit log
│   └── gui_preview.png   # Dashboard preview
└── src/
    ├── jarvis.hpp        # Unified declarations, enums, structs & class interfaces
    └── main.cpp          # Full implementations, algorithms, JarvisGUI, JarvisApp & main()
```

---

## 🧠 Core OOP Concepts Demonstrated

1. **Encapsulation:**
   - `Task` and `UserState` hide private state variables behind range-validated accessors and mutators (`std::clamp` range enforcement).
2. **Abstraction:**
   - Pure virtual base class `Rule` with `virtual RuleResult evaluate(...) const = 0` creates a strict contract for all scoring logic.
3. **Inheritance & Runtime Polymorphism:**
   - 7 distinct rule subclasses (`DeadlineRule`, `PriorityRule`, `EnergyRule`, `TimeRule`, `BatteryRule`, `EmergencyRule`, `DependencyRule`) inherit from `Rule` and are evaluated dynamically via `std::vector<std::unique_ptr<Rule>>`.
4. **Composition:**
   - `JarvisApp` and `JarvisGUI` coordinate `Storage`, `UserState`, and `DecisionEngine`.
   - `Storage` manages the collection of `Task` objects.
5. **Operator Overloading:**
   - Custom `operator<<` for stream formatting and `operator==` for task identity.
6. **Graph Algorithms:**
   - **DFS Cycle Detection:** Depth-First Search on task prerequisite chains to catch circular deadlocks before scheduling.

---

## 🚀 How to Build & Run

### Prerequisites
* C++17 compatible compiler (`clang++` or `g++`)
* Raylib (installed via Homebrew: `brew install raylib`)

### Build with CMake
```bash
cmake -B build
cmake --build build
```

### Launch High-Tech GUI Mode (Default)
```bash
./build/jarvis
```

### Launch Interactive Terminal CLI Mode
```bash
./build/jarvis --cli
```
