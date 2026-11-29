# J.A.R.V.I.S.
### **Judgement and Adaptive Reasoning Virtual Intelligence System**
*Enterprise Decision Intelligence & Burnout Prevention Engine with Automated Deadline Alert System*

---

![J.A.R.V.I.S. Enterprise GUI Dashboard](data/gui_preview.png)

---

## 🎯 The Real Problem JARVIS Solves

Students and software engineers don't struggle because they lack to-do list apps; they struggle because of **decision paralysis, cognitive overload, and burnout**:
1. **Decision Fatigue:** When facing 10+ pending tasks with competing deadlines, which one should you start right now?
2. **Burnout & Energy Mismatches:** Attempting heavy academic or architectural tasks when exhausted leads to frustration, elevated stress, and lower quality work.
3. **Capacity Blindness:** Committing to 6 hours of work in a 2-hour free block.
4. **Deadline Blindness:** Missing high-stakes deadlines due to lack of timely alerts and notifications.
5. **Dependency Bottlenecks:** Starting a task before its prerequisites are completed or getting caught in circular dependency deadlocks.

**JARVIS solves this deterministically** without black-box AI. It computes a transparent, multi-factor decision score considering **deadlines, cognitive energy, available focus time, device battery, and prerequisite dependencies**.

---

## 🎨 Enterprise White GUI (Linear / Stripe / Tailwind Style)

JARVIS features a **hardware-accelerated light enterprise GUI** built using **Raylib 6.2**, designed with clean `#F8FAFC` slate canvas, pure white `#FFFFFF` cards, crisp `#E2E8F0` borders, and royal indigo `#4F46E5` brand accents:

### ⚡ Interactive Navigation & Functions (6 Segmented Tabs)

1. **Executive HUD (Tab 0):**
   - **KPI Metric Stat Cards:** Live Burnout Risk Index (%), Active Workload Hours, Urgent Deadlines count (<24h), and Engine Alignment Score.
   - **Recommended Next Action Hero Card:** Highlights the #1 optimal task with category, priority, duration, stamina requirement, and deadline countdown badges.
   - **Rule Breakdown Chips:** Displays score contributions across all criteria (Urgency, Priority, Energy Fit, Efficiency).
   - **One-Click Actions:** `[Mark Complete & Log]` (instantly updates storage and records in audit history) and `[Send Deadline Email Alert]`.
   - **Upcoming Priority Queue:** Real-time preview of candidate tasks with inline `[Complete]` action.

2. **Task Inventory & Creation Hub (Tab 1):**
   - **Search & Status Filters:** Filter tasks by `All Tasks`, `Pending`, or `Completed`.
   - **Inline Task Creation Drawer:** Interactive title text field, category chips (`Academic`, `Personal`, `Work`, `Emergency`), priority chips (`Low`, `Med`, `High`), energy cost selectors, and duration & deadline sliders.
   - **Interactive Task Rows:** Quick actions on every row (`Done`, `Alert`, `Delete`).

3. **Deadlines Radar & Automated Email Dispatch (Tab 2):**
   - **Urgency Classification Cards:** Monitors `OVERDUE` (expired), `CRITICAL (<24H)`, `APPROACHING (<72H)`, and total monitored tasks.
   - **Email Dispatch Configuration:**
     - Editable recipient email input field (defaults to `aditya.kale@example.com`).
     - Delivery Mode toggle: `[SIMULATED + DESKTOP NOTIFICATION]` (safe local execution with audio ping) vs `[LIVE SMTP]` (direct transmission via `libcurl`).
     - `[Broadcast All Deadlines]` button to mass-dispatch urgent deadline warnings.
     - `[Send Test]` button to immediately verify delivery.
   - **Deadlines Table:** Countdown badges (e.g. `5h remaining`), exact deadline date/time, and direct `[Send Alert Email]` button per task.
   - **Recent Dispatch Audit Log:** Displays real-time entries from `data/alerts.log`.

4. **What-If Scenario Simulator (Tab 3):**
   - **Interactive Sliders:** Simulate hypothetical changes to stamina level (10% to 100%) and task deadline postponement (+1 to +72 hours).
   - **Side-by-Side Comparison:** Compares Live Baseline vs Simulated Scenario Outcome, displaying projected score deltas and burnout risk reductions.

5. **Bottleneck Radar & Capacity (Tab 4):**
   - **Schedule Workload Capacity Bar:** Visual meter measuring required pending workload against the user's available focus window, highlighting capacity deficits.
   - **Conflict & Collision Audit:** Detects circular dependency deadlocks and unmet prerequisites.

6. **Historical Decision Audit Trail (Tab 5):**
   - **Permanent Audit Record:** Logs every completed decision with timestamp, task ID, title, score, and burnout risk classification into `data/history.csv`.
   - `[Export / Save State]` button for manual database synchronization.

---

## 🔔 Automated Multi-Channel Alert System

JARVIS includes a built-in alert and notification system (`AlertService`) capable of dispatching notifications across multiple channels:

1. **macOS Native Desktop Notification Banner:**
   - Triggers native desktop alert banners with audio ping using background `osascript` execution without blocking the 60 FPS GUI rendering loop.
2. **Automated Email Dispatch (libcurl SMTP):**
   - Generates RFC 5322-compliant email payloads containing task details, urgency status, countdown hours, and recommended actions.
   - Configurable for direct SMTP delivery or safe enterprise simulation mode.
3. **Audit Log Persistence:**
   - Appends all notification activity to `data/alerts.log` with timestamp, alert type, recipient, status, and message payload.

---

## 🏗️ Clean 2-File Architecture

The entire project is organized into **exactly two source files** in `src/`, making the design clean, modular, and easy to explain during code reviews, hackathon presentations, and interviews:

```
JARVIS/
├── CMakeLists.txt        # Automated build configuration (finds Raylib, cURL & frameworks)
├── README.md             # Project overview & documentation
├── data/                 # Persistent storage
│   ├── tasks.csv         # Task records with dependencies, deadlines & categories
│   ├── history.csv       # Past decision audit trail
│   ├── alerts.log        # Notification & email dispatch log
│   └── gui_preview.png   # Dashboard preview
└── src/
    ├── jarvis.hpp        # Unified declarations, enums, structs & class interfaces
    └── main.cpp          # Implementations, AlertService, JarvisGUI, JarvisApp & main()
```

---

## 🧠 Core OOP Concepts Demonstrated

1. **Encapsulation:**
   - `Task` and `UserState` encapsulate private member state with range-validated mutators (`std::clamp` enforcement).
2. **Abstraction:**
   - Pure virtual base class `Rule` with `virtual RuleResult evaluate(...) const = 0` establishes the contract for all decision rules.
3. **Inheritance & Runtime Polymorphism:**
   - 7 distinct rule subclasses (`DeadlineRule`, `PriorityRule`, `EnergyRule`, `TimeRule`, `BatteryRule`, `EmergencyRule`, `DependencyRule`) inherit from `Rule` and are evaluated dynamically via `std::vector<std::unique_ptr<Rule>>`.
4. **Composition:**
   - `JarvisApp` and `JarvisGUI` orchestrate `Storage`, `UserState`, `DecisionEngine`, and `AlertService`.
   - `Storage` manages collections of `Task` objects.
5. **Operator Overloading:**
   - Custom `operator<<` for formatted output and `operator==` for task equivalence.
6. **Graph Algorithms:**
   - **DFS Cycle Detection:** Depth-First Search on prerequisite chains to identify circular deadlocks before scheduling.

---

## 🚀 How to Build & Run

### Prerequisites
* C++17 compatible compiler (`clang++` or `g++`)
* Raylib (`brew install raylib`)
* cURL (`libcurl` - included standard with macOS Xcode Command Line Tools)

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
