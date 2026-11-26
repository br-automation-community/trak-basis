# TrakBasis – ACOPOStrak Control Framework

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)
[![Automation Studio](https://img.shields.io/badge/Automation%20Studio-6.7-blue)](https://www.br-automation.com/)
[![mappMotion](https://img.shields.io/badge/mappMotion-6.7.2-green)](https://www.br-automation.com/)

**TrakBasis** is a modular and extensible control framework designed to simplify development with **ACOPOStrak** systems. It provides a foundation for managing power states, shuttle handling, motion commands, and diagnostics.

This framework is especially suited for **closed-loop assemblies** using a **single sector as reference**, but is designed to be extended for more complex topologies.

![Reference closed-loop ACOPOStrak topology](Physical/Config1/Hardware.jpg)

## 📋 Table of Contents

- [What is ACOPOStrak?](#-what-is-acopostrak)
- [Core Functionality](#-core-functionality)
- [Getting Started](#-getting-started)
- [Usage Examples](#-usage-examples)
- [Project Structure](#-project-structure)
- [Development & Testing](#-development--testing)
- [Control Interface](#️-control-interface)
- [Compatibility](#-compatibility)
- [Troubleshooting](#-troubleshooting)
- [Contributing](#-contributing)
- [License](#-license)

## 🎯 What is ACOPOStrak?

**ACOPOStrak** is B&R's intelligent track system that enables flexible transport solutions in automation. It uses magnetic shuttles that move independently along segments, offering:

- **Flexible Motion**: Independent shuttle control with precise positioning
- **Scalable Design**: Modular track segments for custom layouts
- **High Performance**: Fast acceleration and precise control
- **Energy Efficient**: Optimized power management across the system

**Why TrakBasis?**

Every ACOPOStrak project requires the same fundamental procedures:
- **Power Management**: Controlled power-on/off sequences
- **Restore Maneuvers**: Shuttle detection and ID restore after power loss
- **Error Handling**: Assembly, segment, and shuttle error management
- **Motion Control**: Basic movement commands and coordination

**TrakBasis implements these common procedures**, providing a reusable starting point that reduces repetitive application development.

---

## 🔧 Core Functionality

### 1. Power Management
TrakBasis coordinates power-on and power-off sequences for the ACOPOStrak assembly and checks its readiness before enabling movement.

### 2. Shuttle Management
- **Simulation Support**: Automatically adds simulated shuttles when running in simulation mode.
- **Real Mode Detection**: Detects and registers real shuttles after startup.
- **ID Restore**: Restores shuttle identity after power loss using the official `MC_BR_AsmRestoreShData_AcpTrak` function block (mapp Motion 6.7+), which matches shuttles to their previous position within a configurable tolerance and automatically restores UserID, UserState, user data, and absolute movement distance internally — no application logic needed for that part.
- **ID Restore Fallback**: If the official restore can't match a shuttle (`mcACPTRAK_RESTORE_NO_SH_RESTORED`/`mcACPTRAK_RESTORE_IDNOTFOUND`), TrakCtrl doesn't guess — it simply continues to StandStill with that shuttle's UserID left empty. Shuttles can then be identified individually at any time via `Command.Restore.SetUserID` (with `Parameter.Restore.Index`/`UserID`). This is meant for manual identification (e.g. from the HMI) or special cases; automatic identification (e.g. a camera) is better handled by the application's own process, for instance at a process point. The whole remanent store can also be wiped on demand via `Command.Restore.ResetAllShuttleData`.
- **Data Structure**: Provides shuttle status including position, velocity, segment, movement state, and lifecycle data.

> Per-shuttle application user data (product type, traceability, etc.) is intentionally left out of this generic template — each application manages its own data via `MC_BR_ShCopyUserData_AcpTrak` in its own process logic.

### 3. Motion Control
- Supports **absolute positioning** and **velocity commands**.
- Allows external commands to be triggered in a centralized way through a shared interface structure.
- Handles collective halts and coordinated movement restarts.
- **Velocity Override**: Scales shuttle velocity by a percentage without changing the configured `Speed`, applied continuously while the assembly is powered on.

### 4. Diagnostics & Error Handling
- Automatically detects and categorizes assembly, segment, or shuttle errors.
- Identifies the **initiator** of an error and fetches a descriptive message from the system logger.
- Reads error information only from the elements in ErrorStop (no extra load in normal operation) and waits for those reads to complete (at least 200 ms, at most 3 s) before searching the initiator.
- Supports targeted reset procedures per error type (assembly reset or per-shuttle reset).
- Provides structured diagnostic output (`ErrorInfo.ID`, `ErrorInfo.Text`, `ErrorInfo.Initiator`) for easy integration with HMIs or remote clients.

---

## 🚀 Getting Started

### Prerequisites

Before using TrakBasis, ensure you have:

- **Automation Studio 6.7** installed
- **mappMotion 6.7.2** technology package and the runtime licenses required by your target
- **ACOPOStrak hardware** (or simulation environment)
- Basic knowledge of **Structured Text (ST)** programming

### Installation & Setup

> ⚠️ **Note**: This repository is for development and testing of TrakBasis itself. For use in your projects, download the latest release package.
> Published releases are stable snapshots and may not contain changes that are still under development on the main branch. Check the release notes before importing.

#### Step 1: Import TrakBasis Package

1. **Download** the latest release package from the [Releases](../../releases) section
2. **Open** your existing Automation Studio project
3. **Import the package**:
   - Go to **Project** → **Import...**
   - Select the downloaded TrakBasis package file
   - Follow the import wizard to add all required files to your project

#### Step 2: Configure References and Limits

Update the `Reference.st` file to match your ACOPOStrak hardware configuration:

```st
// Update these lines to match your hardware configuration
AdrAssembly := ADR(gAssembly_1);        // Your assembly name
AdrSector := ADR(Sector_1);             // Your default sector name
AssemblyName := 'gAssembly_1';          // Assembly identifier
```

Then review the capacity constants in `TrakBasis.var`:

```st
TRAK_MAX_SEGMENT : UINT := 12;
TRAK_MAX_SHUTTLE : UINT := 40;
TRAK_SH_USER_DATA_SIZE : UINT := 0;
```

- `TRAK_MAX_SHUTTLE` must match `MaxShuttleCount` in the assembly configuration.
- `TRAK_MAX_SEGMENT` must be at least the number of configured segments.
- `TRAK_SH_USER_DATA_SIZE` must match the shuttle stereotype if application user data is used.

#### Step 3: Hardware Configuration

Ensure your ACOPOStrak hardware is properly configured in the **Physical View**:
- Assembly configuration matches your physical setup
- Sectors and segments are properly defined
- The assembly's **Backup and restore data** variable is set to `gTrakShBackupRestoreData`
- The assembly's **Assembly features** includes the shuttle auto-attach feature described below
- mappMotion configuration is deployed to the target

#### Shuttle Auto-Attachment on Real Hardware

`Config_4.assemblyfeature` configures the `ShtSectorAutoAttach` assembly feature. `Config_1.assembly` references this feature and gives `Sector_1` the highest attachment priority. During real-hardware startup, detected shuttles must be attached to a sector before the motion commands can operate on them. Without this feature, shuttles can remain assigned to the internal sector, and `Move.Absolute` and `Move.Velocity` commands will not execute.

Keep `Config_4.assemblyfeature` registered in `mappMotion/Package.pkg` and referenced from `Config_1.assembly` under **Assembly features** when importing or adapting TrakBasis. If the application's default sector is not `Sector_1`, update the `SectorRef` in `Config_4.assemblyfeature` to the intended sector.

<img width="1501" height="567" alt="image" src="https://github.com/user-attachments/assets/6d6913b4-8956-4ac6-be32-8b0ec0cdc996" />

This configuration is not strictly required in simulation: TrakBasis adds simulated shuttles directly to the software-selected sector. It is nevertheless required for the supplied configuration when deploying to real ACOPOStrak hardware.

For simulation, review the defaults in `InitSequence.st`. The supplied project creates 20 shuttles starting at 0.1 m with 0.06 m separation:

```st
pTrakCtrl.Parameter.SimulationParameters.Position := 0.1;
pTrakCtrl.Parameter.SimulationParameters.Quantity := 20;
pTrakCtrl.Parameter.SimulationParameters.Separation := 0.06;
```

#### Step 4: Start Using TrakBasis

Continue with the [Basic Assembly Control](#basic-assembly-control) example. Keep `Command.Power` set while the assembly should remain powered; movement and restore commands are one-shot requests that TrakBasis clears after accepting them.

## 💡 Usage Examples

### Basic Assembly Control

```st
// Wait for system ready, then power on the assembly
IF gTrakCtrl.Status.ReadyForPowerOn THEN
    gTrakCtrl.Command.Power := TRUE;
END_IF

// Check if assembly is powered on and ready for operation
IF gTrakCtrl.Status.PowerOn THEN
    // Assembly is powered and ready for shuttle operations
    // Keep Command.Power := TRUE as long as system should remain energized
END_IF
```

### Shuttle Movement (All Shuttles)

```st
// Configure movement parameters
gTrakCtrl.Parameter.Move.Position := 1.5;           // meters
gTrakCtrl.Parameter.Move.Speed := 1.0;              // m/s  
gTrakCtrl.Parameter.Move.Acceleration := 5.0;       // m/s²
gTrakCtrl.Parameter.Move.Deceleration := 5.0;       // m/s²
gTrakCtrl.Parameter.Move.Direction := mcDIR_POSITIVE;

// Ensure assembly is powered on before movement
IF gTrakCtrl.Status.PowerOn THEN
    // Move all shuttles to absolute position (elastic movement)
    gTrakCtrl.Command.Move.Absolute := TRUE;
    
    // Or move all shuttles with velocity
    // gTrakCtrl.Command.Move.Velocity := TRUE;
    
    // Stop all shuttle movements
    // gTrakCtrl.Command.Move.Halt := TRUE;
END_IF
```

### Velocity Override

```st
// Scale shuttle velocity to 50% of the configured Speed
gTrakCtrl.Parameter.Override.Factor := 50.0;    // percentage (0-100)
gTrakCtrl.Parameter.Override.Enable := TRUE;

// Disable the override (shuttles move at the unscaled configured Speed)
gTrakCtrl.Parameter.Override.Enable := FALSE;
```

The override is only applied to the FB while `Status.PowerOn` is `TRUE`; `Factor` is clamped to the 0–100 range before being applied. Whenever `Enable` is `FALSE`, a second `MC_BR_AsmSetOverride_AcpTrak` instance explicitly commands the assembly back to a factor of `1.0`, so the override is actively reset rather than just left inactive.

### Error Handling

TrakBasis provides unified error handling for both hardware and application errors:

```st
// Check for any error (hardware or application)
IF gTrakCtrl.Status.Error THEN
    // Get error information from Status.ErrorInfo
    ErrID := gTrakCtrl.Status.ErrorInfo.ID;
    ErrText := gTrakCtrl.Status.ErrorInfo.Text;
    ErrInitiator := gTrakCtrl.Status.ErrorInfo.Initiator;
    
    // Check error source
    IF gTrakCtrl.Status.ErrorInfo.Initiator = 'Application' THEN
        // Application error (e.g., configuration issues, safety violations)
        // These can be reset immediately after addressing the root cause
    ELSE
        // Hardware error (assembly, segment, or shuttle)
        // Initiator will contain the component name (e.g., 'Assembly', 'Segment_01', 'Sh_1')
    END_IF

    // Request a reset for one cycle only, after the cause has been corrected
    IF OperatorResetRequest THEN
        gTrakCtrl.Command.ErrorReset := TRUE;
    END_IF
END_IF
```

**Error Types:**
- **Hardware Errors**: Assembly, segment, or shuttle faults detected by the motion system
- **Application Errors**: Configuration or capacity issues detected by TrakBasis logic (e.g., shuttle count exceeding the configured maximum), and failures of the power-on sequence
- **Rejected Commands**: Commands rejected while the assembly is running (move, halt, restore). They do not enter the error state (see below)

**Rejected commands:**

A rejected `Command.Move.Absolute`, `Command.Move.Velocity`, `Command.Move.Halt`, `Command.Restore.SetUserID` or `Command.Restore.ResetAllShuttleData` does not stop the line. TrakCtrl fills `Status.ErrorInfo` with the reason (the rejected FB's error, or an application error such as 105) while `Status.Error` stays `FALSE`, and keeps the assembly powered. For a rejected move, the shuttles that were not commanded yet are skipped.

```st
IF NOT gTrakCtrl.Status.Error AND (gTrakCtrl.Status.ErrorInfo.ID <> 0) THEN
    // The last command was rejected, e.g. ErrorInfo.Initiator = 'MC_BR_ElasticMoveVel', ErrorInfo.Text = 'Velocity-move command rejected.'
    // Outside the error state ErrorReset only clears ErrorInfo, nothing is powered off
    gTrakCtrl.Command.ErrorReset := TRUE;
END_IF
```

A real error always takes priority and overwrites `ErrorInfo`.

**Error behavior:**
- TrakCtrl does not stop the shuttles on its own when an error occurs: the stop policy belongs to the application. Only hardware errors that put the assembly in ErrorStop stop the shuttles, and that is done by the motion system itself.
- `Command.Move.Halt` is still accepted in the error state, so shuttles that keep moving (e.g. after an application error or a single shuttle in ErrorStop) can be stopped without resetting the error.
- `Command.Move.Absolute` and `Command.Move.Velocity` are discarded while in the error state, so they are never executed unexpectedly after recovery.
- The assembly stays powered until `Command.ErrorReset`; once all hardware errors are gone, the reset powers the assembly off and returns to the disabled state.
- Errors raised during initialization (e.g. no segments, too many segments) are also cleared with `Command.ErrorReset`. After the reset, the initialization sequence is retried automatically. Configuration errors (102–104) come from constants or the assembly configuration: fix them and transfer the project. The retry only helps with transient errors such as a rejected `MC_BR_AsmGetSegment`.

Application errors use the symbolic values from `TrakApplicationErrorEnum`:

| Error | ID | Description |
|-------|----|-------------|
| `TRAK_APP_ERR_SIM_SH_COUNT_MAX` | 100 | Requested simulation shuttle count exceeds `TRAK_MAX_SHUTTLE` |
| `TRAK_APP_ERR_SH_COUNT_MAX` | 101 | Detected shuttle count exceeds `TRAK_MAX_SHUTTLE` |
| `TRAK_APP_ERR_SEG_COUNT_MAX` | 102 | Detected segment count exceeds `TRAK_MAX_SEGMENT` |
| `TRAK_APP_ERR_SEG_INDEX_MAX` | 103 | Segment enumeration would access outside the configured array |
| `TRAK_APP_ERR_NO_SEGMENTS` | 104 | No segments were detected during initialization |
| `TRAK_APP_ERR_RESTORE_INDEX` | 105 | `Parameter.Restore.Index` is out of range or has no valid shuttle (rejected command, does not raise `Error`; see above) |

### Shuttle Restore Configuration

`MC_BR_AsmRestoreShData_AcpTrak` requires the following Automation Studio configuration:

1. Open `mappMotion → Config_1.assembly → Shuttles → Backup and restore data` in the **Configuration View**.
2. Set the option to **Used**.
3. Set **Variable** to `gTrakShBackupRestoreData`.

<img width="840" height="438" alt="image" src="https://github.com/user-attachments/assets/a515ade3-6162-4b3c-bd02-86aa95c3eaa4" />

*The assembly configuration must show `Backup and restore data` as `Used` and reference `gTrakShBackupRestoreData`.*

The variable is declared as a `VAR RETAIN ARRAY OF USINT` in `TrakBasis.var`. Its size is calculated as `TRAK_MAX_SHUTTLE * (68 + TRAK_SH_USER_DATA_SIZE)`, where 68 bytes per shuttle is the minimum backup overhead.

`TRAK_SH_USER_DATA_SIZE` reserves bytes for application-level shuttle data. If the application uses `MC_BR_ShCopyUserData_AcpTrak`, this constant must match the user-data structure size and the shuttle stereotype's `UserData.Size` in `Config_3.shuttlestereotype`.

`Restore.Enable` is `FALSE` by default. To enable automatic restore, set it to `TRUE` in the task and configure the assembly's **Backup and restore data** option as **Used** with `gTrakShBackupRestoreData`.

```st
// Configure shuttle restore parameters
gTrakCtrl.Parameter.Restore.Enable := TRUE;      // Enable position restoration
gTrakCtrl.Parameter.Restore.Tolerance := 0.01;    // meters tolerance for restore

// Check restore status
IF gTrakCtrl.Status.RestoreSuccess THEN
    // All detected shuttles were restored successfully
ELSE
    // Not all shuttles matched; system still reaches StandStill, unmatched shuttles keep an empty
    // UserID until identified individually (see below)
END_IF

// Identify a shuttle manually by index, e.g. from the HMI:
gTrakCtrl.Parameter.Restore.Index := 0;
gTrakCtrl.Parameter.Restore.UserID := 'Sh_0';
gTrakCtrl.Command.Restore.SetUserID := TRUE;

// A rejected command does not stop the line: a wrong Index (error 105) or a UserID rejected by
// MC_BR_ShSetUserID is reported in Status.ErrorInfo (Status.Error stays FALSE)

// Or wipe the whole remanent store on demand:
gTrakCtrl.Command.Restore.ResetAllShuttleData := TRUE;
```

## 📁 Project Structure

```
TrakBasis/
├── Logical/
│   ├── Global.typ              # Global type definitions
│   ├── Global.var              # Global variables
│   ├── Libraries/              # External library dependencies
│   ├── TrakBasis/
│   │   ├── TrakBasis.typ       # Main type definitions
│   │   ├── TrakBasis.var       # Configuration variables
│   │   └── TrakCtrl/
│   │       ├── TrakCtrl.st     # Main control program
│   │       ├── Commands.st     # Command handling
│   │       ├── Reference.st    # Reference management
│   │       ├── InitSequence.st # Initialization logic
│   │       ├── TrakCtrl.typ    # Control type definitions
│   │       └── TrakCtrl.var    # Control variables
│   └── UnitTest/               # B&R Unit Test project and TrakCtrl tests
├── Physical/
│   └── Config1/
│       ├── Hardware.jpg        # Reference closed-loop topology
│       └── 5PC900_TS17_00/mappMotion/
│           ├── Config_1.assembly
│           ├── Config_2.sector
│           ├── Config_3.shuttlestereotype
│           └── Config_4.assemblyfeature
└── README.md
```

## 🧪 Development & Testing

The repository includes a B&R Unit Test suite under `Logical/UnitTest/utTrakCtrl`. The fixtures run in sequence in simulation and cover:

- communication readiness, power-on, absolute movement, velocity movement, and halt behavior;
- rejected commands (a rejected move and an invalid `Parameter.Restore.Index`): `ErrorInfo` is filled without raising `Error`, and `ErrorReset` clears it without powering off;
- halting movement not commanded by TrakCtrl (a velocity move frozen and resumed with the speed override);
- `Command.Restore.ResetAllShuttleData` requested during the whole power-on sequence, overlapping the automatic restore;
- error handling with errors generated on purpose (`MC_BR_SegCommandError_AcpTrak`, `MC_BR_CommandError` on a shuttle, `MC_BR_AsmCommandError_AcpTrak`), all with `mcERROR_STOP_CMD`: the initiator reported in `ErrorInfo` is the faulty segment or shuttle, and `ErrorReset` recovers so the assembly can be powered on again. These function blocks also work in simulation; note that they only accept some `McErrorCmdEnum` values (see their help).

Run the suite from Automation Studio (`UtTestConfiguration.xml`) or by opening `http://<PLC-IP>/WsTest/utTrakCtrl` in a browser; the result is returned as XML. Start from a warm restart so TrakCtrl begins in the disabled state.

The initialization error retry and `Command.Move.Halt` in the error state are not covered by this suite. Add or update tests when changing these behaviors.

## 🎛️ Control Interface

TrakBasis provides a global control variable `gTrakCtrl` that serves as the main interface for all operations.

### Global Control Variable

```st
// Access the TrakBasis control interface anywhere in your project
gTrakCtrl : TrakCtrlType;
```

### Command Interface

Use `gTrakCtrl.Command` to control the system:

| Command | Type | Description |
|---------|------|-------------|
| `Power` | BOOL | Powers on/off the ACOPOStrak assembly (must remain TRUE while powered) |
| `Move.Absolute` | BOOL | Moves all shuttles to absolute position (elastic movement) |
| `Move.Velocity` | BOOL | Moves all shuttles with velocity within predefined sector |
| `Move.Halt` | BOOL | Stops the movement for all shuttles |
| `ErrorReset` | BOOL | Resets any errors (hardware or application); outside the error state it only clears the `ErrorInfo` of a rejected command |
| `Restore.SetUserID` | BOOL | Manual identification: assigns `Parameter.Restore.UserID` to the shuttle at `Parameter.Restore.Index` |
| `Restore.ResetAllShuttleData` | BOOL | Wipes the remanent shuttle backup/restore store (`mcACPTRAK_RESTORE_RESET_DATA`) |

### Parameter Interface

Configure movement and system parameters via `gTrakCtrl.Parameter`:

| Parameter | Type | Description |
|-----------|------|-------------|
| `Move.Position` | LREAL | Target position for movement commands (meters) |
| `Move.Speed` | REAL | Movement velocity (m/s) |
| `Move.Acceleration` | REAL | Movement acceleration (m/s²) |
| `Move.Deceleration` | REAL | Movement deceleration (m/s²) |
| `Move.Direction` | McDirectionEnum | Movement direction (mcDIR_POSITIVE/mcDIR_NEGATIVE) |
| `Restore.Enable` | BOOL | Automatic restore at power-on: enable shuttle restoration |
| `Restore.Tolerance` | LREAL | Automatic restore at power-on: position tolerance (meters) |
| `Restore.Index` | UINT | Manual identification: index in `Status.Shuttle[]` of the shuttle to identify with `Command.Restore.SetUserID` |
| `Restore.UserID` | STRING[32] | Manual identification: UserID to assign with `Command.Restore.SetUserID` |
| `SkipShuttleIdentification` | BOOL | Bypass delete/add/detect/restore-ID at power-on and reuse the last known `Status.Shuttle[]` data. Only safe for a controlled stop where the physical shuttle layout hasn't changed and the CPU hasn't been reset |
| `Override.Enable` | BOOL | Enables the velocity override (applied only while `Status.PowerOn` is `TRUE`) |
| `Override.Factor` | REAL | Velocity override percentage, clamped to 0–100, applied as a multiplication factor on shuttle velocity |
| `SimulationParameters.Position` | LREAL | Initial position of the first simulated shuttle (meters) |
| `SimulationParameters.Separation` | LREAL | Separation between simulated shuttles (meters) |
| `SimulationParameters.Quantity` | UINT | Number of shuttles created in simulation |

### Status Interface

Monitor system state through `gTrakCtrl.Status`:

| Status | Type | Description |
|--------|------|-------------|
| `CommunicationReady` | BOOL | Communication possible with assembly |
| `ReadyForPowerOn` | BOOL | Assembly can be powered on |
| `PowerOn` | BOOL | Assembly is powered on |
| `MovementDetected` | BOOL | Movements detected in assembly |
| `Error` | BOOL | Error present in system (hardware or application) |
| `RestoreSuccess` | BOOL | All detected shuttles were matched by automatic restoration |
| `PLCopenState` | TrakCtrlStatusPLCopenStateType | Assembly PLCopen states |
| `Segment[]` | ARRAY | Segment status and diagnostic information |
| `Shuttle[]` | ARRAY | Shuttle references, state, position, and lifecycle information |

### Error Information

Access error details via `gTrakCtrl.Status.ErrorInfo`:

| Error Info | Type | Description |
|------------|------|-------------|
| `ID` | DINT | Error identifier |
| `Text` | STRING[255] | Human-readable error description |
| `Initiator` | STRING[32] | Error source: 'Application' for application errors, or component name for hardware errors |

### Shuttle Data

Individual shuttle information is available in `gTrakCtrl.Status.Shuttle[index]`:

| Property | Type | Description |
|----------|------|-------------|
| `Valid` | BOOL | Shuttle data is valid |
| `ID` | UDINT | Shuttle identifier |
| `Name` | STRING[32] | Shuttle UserID restored or assigned by the application |
| `ActPosition` | LREAL | Current shuttle position (meters) |
| `ActVelocity` | REAL | Current shuttle velocity (m/s) |
| `ActSector` | STRING[32] | Current sector name |
| `TotalMoveDistance` | LREAL | Total distance moved by shuttle (meters) |
| `State` | TrakCtrlStatusShuttleStateType | Shuttle PLCopen states |

### Segment Data

Segment information is available in `gTrakCtrl.Status.Segment[index]`:

| Property | Type | Description |
|----------|------|-------------|
| `Valid` | BOOL | Segment data is valid |
| `Name` | STRING[32] | Segment name (for diagnostics) |
| `State` | TrakCtrlStatusSegmentState | Segment PLCopen states |
| `Info.TempBalancer` | REAL | Internal segment temperature |
| `Info.TempSensor` | REAL | Backside segment temperature |
| `Info.TempAir` | REAL | Segment CPU temperature |
| `Info.Voltage` | REAL | DC segment voltage |
| `Info.PowerConsumption` | REAL | Segment power consumption |

---

## ✅ Compatibility

TrakBasis is developed and tested with:

- **Automation Studio 6.7.0**
- **mappMotion 6.7.2**

> Shuttle ID restore uses `MC_BR_AsmRestoreShData_AcpTrak`, which is available from mappMotion 6.7. Earlier versions are not supported. Other Automation Studio 6.x and mappMotion versions have not been validated.
>
> Backporting to Automation Studio 4 is not supported due to structural and library differences.

---

## 🔧 Troubleshooting

### Common Issues

**Assembly won't power on**
- ✅ Verify hardware configuration matches physical setup
- ✅ Check that all segments are properly connected
- ✅ Ensure mappMotion configuration is deployed
- ✅ Verify no hardware errors in logger

**Shuttles not detected**
- ✅ Confirm shuttles are properly placed on track
- ✅ Check if running in simulation mode vs. real mode
- ✅ Verify assembly is fully powered before detection
- ✅ Review shuttle positioning and segment assignment

**Movement commands not executing**
- ✅ Ensure assembly is in ready state
- ✅ Check for active errors that block movement
- ✅ Verify the corresponding `Status.Shuttle[index].Valid` value is `TRUE`
- ✅ Confirm position is within valid track range

**Simulation shuttles not appearing**
- ✅ Verify `DiagCpuIsSimulated()` returns TRUE
- ✅ Check simulation configuration in mappMotion
- ✅ Ensure assembly initialization completes successfully

### Getting Help

- 📖 **B&R Help**: Built-in Automation Studio help system
- 🌐 **B&R Community**: [community.br-automation.com](https://community.br-automation.com)
- 📧 **Issues**: Report bugs via GitHub Issues
- 📚 **Documentation**: ACOPOStrak and mappMotion user manuals

---

## 🤝 Contributing

We welcome contributions to improve TrakBasis! Here's how you can help:

### How to Contribute

1. **Fork** the repository
2. **Create** a feature branch (`git checkout -b feature/amazing-feature`)
3. **Commit** your changes (`git commit -m 'Add amazing feature'`)
4. **Push** to the branch (`git push origin feature/amazing-feature`)
5. **Open** a Pull Request

### Guidelines

- Follow existing code style and conventions
- Add comments for complex logic
- Test your changes thoroughly
- Update documentation as needed
- Keep commits focused and well-described

### Areas for Contribution

- 🔧 Additional motion commands and features
- 🧪 Test cases and validation scenarios
- 📖 Documentation improvements
- 🐛 Bug fixes and performance optimizations
- 🌐 Multi-sector and complex topology support

---

## 📄 License

This project is licensed under the **MIT License** - see the [LICENSE](LICENSE) file for details.

---

## 🙏 Acknowledgments

- **B&R Spain** created and maintains TrakBasis
- **B&R Industrial Automation** develops the ACOPOStrak technology and mappMotion framework
- **Community contributors** help improve the framework through issues and pull requests

---

*Created by B&R Spain and open to community contributions.*
