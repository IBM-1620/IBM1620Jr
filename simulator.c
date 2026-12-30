//======================================================================================================================
//
//  simulator.c - simulator thread
//
//  IBM 1620 Jr Project, Computer History Museum, 2017-2027
//
//  To recreate the experience (visual, auditory, tactile, visceral) of running historic software on a 1960s-era
//  computer.
//
//    Dave Babcock  - project lead, simulator, firmware, software, website
//   David Brock    - CHM sponsor
//   Steve Casner   - hardware, software
//     Joe Fredrick - hardware, firmware
//    Paul Kimpel   - simulator, website
//     Len Shustek  - CHM advisor
//     Dag Spicer   - CHM advisor
//   David Wise     - IBM 1620 expert
//
//======================================================================================================================

#include "defines.h"
#include "data.h"
#include "frontpanel.h"
#include "io.h"
#include "typewriter.h"
#include "utilities.h"
#include "simulator.h"

#define _GNU_SOURCE 1
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/types.h>

// Function declarations
void *Simulator(void *arg);
static        void InitializeSimulator(void);
static        void ResetSimulator(void);
static inline bool TestLiveSwitch(int sw);
static inline bool TestSwitch(int sw);
static inline void SetLight(int lite, bool offOn);
static        void UpdateDisplay(void);
static inline bool ValidAddress(int addr);
static inline bool ValidEvenAddress(int addr);
static inline bool ValidOddAddress(int addr);
static        bool ReadMemory(int marsId);
static        bool ReadPairMemory(int marsId, int align);
static        bool WriteMemory(int marsId);
static        bool WritePairMemory(int marsId, int value, int align);
static inline void ClearTriggers(void);
static inline void SetTrigger(int trig, bool offOn);
static inline bool TestTrigger(int trig);
static inline bool TestCycleTrigger(int trig);
static        bool TestBranch(int bc);
static inline void ClearRegisters(void);
static inline void ClearMAR(void);
static inline void CopyMAR(int dst, int src);
static inline void SetMAR(int marsId, int value);
static inline void LoadMAR(int marsId);
static inline void IncrementMAR(int marsId, int inc);
static inline void SaveMAR(int marsId);
static inline void ClearMARs(void);
static inline void ClearSingleMAR(int marsId);
static inline void ClearMBR(void);
static inline void ClearMDR(void);
static inline void ClearDR(void);
static inline void ClearOpR(void);
static inline void ClearMQR(void);
static inline void ClearSABR(void);
static inline void SetDigit(volatile struct digit *d, int value);
static inline void CopyDigit(volatile struct digit *dst, volatile struct digit *src);
static inline void SetMBR(int valueEven, int valueOdd);
static inline void SetMDR(int value);
static inline void SetDR(int value10, int value01);
static inline void SetOpR(int value10, int value01);
static inline void SetMQR(int value);
static inline void SetSABR(int value10, int value01);
static inline void SetMDRFlag(bool flag);
static inline void TimeLog(char *msg);

static inline bool M2Comp(void);
static inline void M2SetComp(bool offOn);
static inline void M2FlipComp(void);
static inline void M2FlipTrigger(int trig);
static volatile struct digit *M2RegDigit(volatile struct maRegister *r, int pos);
static void M2UpdateRegValue(volatile struct maRegister *r);
static inline int M2GetRegDigit(volatile struct maRegister *r, int pos);
static inline void M2SetRegDigit(volatile struct maRegister *r, int pos, int digit);
static inline void M2ClearReg(volatile struct maRegister *r);
static inline void M2CopyReg(volatile struct maRegister *dst, volatile struct maRegister *src);
static void M2CopyRegNoFlags(volatile struct maRegister *dst, volatile struct maRegister *src);
static void M2SetRegValue(volatile struct maRegister *r, int value);
static void M2IncrReg(volatile struct maRegister *r, int inc);
static void M2DecrReg(volatile struct maRegister *r, int dec);
static inline void M2ClearXR(void);
static inline void M2AddXR(int bits);
static inline void M2SetIndexMAR(void);
static inline void M2IncrMQ(void);
static bool M2Fetch(void);
static inline bool M2MAREven(void);
static inline int M2MBRDigit(bool even);
static inline int M2MARDigit(void);
static bool M2Store(int digit);
static bool M2StoreNoFlag(int digit);
static bool M2StorePair(int even, int odd);
static bool M2StorePairNoFlags(int even, int odd);
static inline void M2UpdateDRValue(void);
static inline int M2GetDREven(void);
static inline int M2GetDROdd(void);
static inline void M2SetDREven(int digit);
static inline void M2SetDROdd(int digit);
static inline void M2ResetDREven(void);
static inline void M2ResetDROdd(void);
static inline void M2SetDRDigits(int value10, int value01);
static int M2ShiftDREvenOdd(void);
static int M2AddDigits(int addend);
static void M2Panic(char *msg);
static bool M2TestIndicator(int code);
static void M2ResetICycle(void);
static void M2EnterICycle(void);
static void M2EnterIndexing(void);
static void M2EnterIndirecting(void);
static void M2ContinueAddressing(void);
static void M2BeginIO(void);
static void M2ExitIO(void);
static void M2ExitAddressing(void);
static void M2EnterECycle(void);
static void M2EnterAdd(void);
static void M2EnterTransmit(void);
static void M2ChangeFPMode(void);
static void M2EnterFPScan(void);
static void M2EnterFPShift(void);
static void M2EnterFPFractionAdd(void);
static void M2EnterFPFractionCompare(void);
static void M2EnterFPMultiply(void);
static void M2EnterFPLD(void);
static void M2EnterFPDivide(void);
static void M2EnterFPExponentModify(void);
static void M2EnterFPExponentTransmit(void);
static void M2EnterFPFalseTransmit(void);
static void M2EnterFPResultTransmit(void);
static void M2EnterFPDigitForce(void);
static void M2CheckFPExponentOfloUflo(void);
static void M2StepE1FPScan05(void);
static void M2StepE2FPScan05(void);
static void M2StepE1FPScanP(void);
static void M2CountCR1(void);
static void M2StepE2FPScanP(void);
static void M2StepE1FPScanQ(void);
static void M2StepE2FPScanQ(void);
static void M2StepE1FPScanZero(void);
static void M2StepE2FPScanZero(void);
static void M2StepE1FPExponentTransmit(void);
static void M2StepE2FPExponentTransmit(void);
static void M2StepE1FPResultTransmit(void);
static void M2StepE2FPResultTransmit(void);
static void M2StepE1FPFalseTransmit(void);
static void M2StepE2FPFalseTransmit(void);
static void M2StepE1FPShift05(void);
static void M2StepE2FPShift05(void);
static void M2StepE1FPShift08(void);
static void M2StepE2FPShift08(bool even);
static void M2StepE1FPShiftRight(void);
static void M2StepE2FPShiftRightP(void);
static void M2StepE2FPShiftRightNormalize(void);
static void M2StepE1FPShiftLeft(void);
static void M2StepE2FPShiftLeftNormalize(void);
static void M2StepE1FPExponentAdd(void);
static void M2StepE2FPExponentAdd(void);
static void M2StepE1FPExponentModify(void);
static void M2StepE2FPExponentModify(void);
static void M2StepE1FPFractionAdd(void);
static void M2StepE2FPFractionAdd(void);
static void M2StepE2FPDigitForce(void);
static void M2StepE2Addition(bool compare, bool even);
static void M2StepE1Multiply(void);
static void M2StepE2Multiply(void);
static void M2StepE1LoadDividend(void);
static void M2StepE2LoadDividend(void);
static void M2StepE1Divide(void);
static void M2StepE2Divide(void);
static void M2StepE2ModifyIndex(void);
static void M2StepE2LoadStoreIndex(void);
static void M2StepE2IO(void);
static void M2StepICycle1(void);
static void M2StepICycle2(void);
static void M2StepICycle3(void);
static void M2StepICycle4(void);
static void M2StepICycle5(void);
static void M2StepICycle6(void);
static void M2StepIndexing(void);
static void M2SetAddressFromXBR(void);
static void M2StepIndirecting1(void);
static void M2StepIndirecting2(void);
static void M2StepIndirecting3(void);
static void M2StepECycle1(void);
static void M2StepECycle2(void);
static void M2StepECycle3(void);
static void M2StepECycle4(void);
static void M2StepECycle5(void);

// Data
pthread_t simulatorThread;


// Start simulator
void StartSimulator(void) {
    int rc = pthread_create(&simulatorThread, NULL, Simulator, NULL);
    if (rc != 0) {
        (void)printf("Failed to create simulator thread: %s\n", strerror(rc));
        exit(-1);
    }
}

// Stop simulator
void StopSimulator(void) {
    (void)pthread_join(simulatorThread, NULL);
}

// Simulator thread
void *Simulator(void *arg) {
    int powerDelay = 0;
    long long syncTime = 0L;
    int timerFile = 0;
    char *timerFilename = (char*)"/dev/mem";
    void *timerMmap = NULL;
    volatile long long *counter = NULL;
    int temp = 0;
    int temp2 = 0;
    char chr = 0;
    int value = 0;
    pthread_t threadId = pthread_self();

    // Lock simulator thread on CPU 1
    cpu_set_t cpus;
    CPU_ZERO(&cpus);
    CPU_SET(1, &cpus);
    if (pthread_setaffinity_np(threadId, sizeof(cpu_set_t), &cpus) != 0) {
        (void)printf("Simulator CPU affinity failed: %s\n", strerror(errno));
        exit(-1);
    }
    // Set scheduler type and priority
    struct sched_param sparam = { 1 };
    if (pthread_setschedparam(threadId, SCHED_FIFO, &sparam) != 0) {
        (void)printf("Simulator SCHED_FIFO scheduler failed: %s\n", strerror(errno));
        exit(-1);
    }

    // Adjust signal mask for this thread
    sigset_t blockSignals;
    sigemptyset(&blockSignals);
    sigaddset(&blockSignals, SIGABRT);
    sigaddset(&blockSignals, SIGHUP);
    sigaddset(&blockSignals, SIGINT);
    sigaddset(&blockSignals, SIGQUIT);
    sigaddset(&blockSignals, SIGTERM);
    sigaddset(&blockSignals, SIGUSR2);
    pthread_sigmask(SIG_BLOCK, &blockSignals, NULL);

    // Initialize simulator
    powerState = POWER_OFF;
    InitializeSimulator();

    // Open the system timer
    timerFile = open(timerFilename, O_RDONLY);
    if (timerFile < 0) {
        (void)printf("Failed to open system timer: %s\n", strerror(errno));
        exit(-1);
    }
    timerMmap = mmap(NULL, BCM2835_PAGE_SIZE, PROT_READ, MAP_SHARED, timerFile, BCM2835_SYSTEM_TIMER);
    if (timerMmap == MAP_FAILED) {
        (void)printf("Timer mmap failed: %s\n", strerror(errno));
        exit(-1);
    }
    counter = (long long*)(timerMmap + BCM2835_COUNTER_OFFSET);

    // Get sync time baseline
    syncTime = *counter;

    while (simulationRunning) {

        lastRunState = runState;
        (void)memcpy((void *)&cycleTriggers, (void *)&triggers, sizeof(triggers));

        // Special built-in program load
        if ((powerState == POWER_OFF) && !TestSwitch(SPARE_1_SWITCH) && TestSwitch(RESET_SWITCH)) {
            temp = (TestSwitch(PROGRAM_1_SWITCH) ? 0x8 : 0) | (TestSwitch(PROGRAM_2_SWITCH) ? 0x4 : 0) |
                   (TestSwitch(PROGRAM_3_SWITCH) ? 0x2 : 0) | (TestSwitch(PROGRAM_4_SWITCH) ? 0x1 : 0);
            cmemCount = 1;
            cmemFiles[0] = programFiles[temp];
            if (cmemFiles[0] != NULL) {
                LoadMemory(cmemCount, cmemFiles);
                SetTabs();
            }
        }

        // Special DISPLAY MAR setting
        if ((powerState == POWER_OFF) && !TestSwitch(SPARE_1_SWITCH) && TestSwitch(DISPLAY_MAR_SWITCH)) {
            displayMAROpt = !displayMAROpt;
            (void)printf("Display MAR = %s\n", (displayMAROpt ? "TRUE" : "FALSE"));
        }

        // Special INSERT setting
        if ((powerState == POWER_OFF) && !TestSwitch(SPARE_1_SWITCH) && TestSwitch(INSERT_SWITCH)) {
            (void)memset((void *)memory, 0, sizeof(memory));
            (void)printf("Memory cleared\n");
        }

        // Special START setting
        if ((powerState == POWER_OFF) && !TestSwitch(SPARE_1_SWITCH) && TestSwitch(START_SWITCH)) {
            if (cpuModel == 1) {
                cpuModel = 2;
                cycleTime = CYCLE_TIME_MODEL_2;
                powerOnWait = POWER_ON_WAIT_MODEL_2;
                tyIOCycleWait = TY_IO_CYCLE_WAIT_MODEL_2;
                cdIOCycleWait = CD_IO_CYCLE_WAIT_MODEL_2;
                i1Cycle = FIRST_CYCLE_MODEL_2;
                insertCycle = INSERT_CYCLE_MODEL_2;
                SetTestMode(MODEL_2_TEST);
                modelCycleCount = MODEL_2_CYCLE_COUNT;
            } else {
                cpuModel = 1;
                cycleTime = CYCLE_TIME_MODEL_1;
                powerOnWait = POWER_ON_WAIT_MODEL_1;
                tyIOCycleWait = TY_IO_CYCLE_WAIT_MODEL_1;
                cdIOCycleWait = CD_IO_CYCLE_WAIT_MODEL_1;
                i1Cycle = FIRST_CYCLE_MODEL_1;
                insertCycle = INSERT_CYCLE_MODEL_1;
                SetTestMode(MODEL_1_TEST);
                modelCycleCount = MODEL_1_CYCLE_COUNT;
            }
            (void)printf("Model = %d\n", cpuModel);
        }
        if ((testMode == MODEL_1_TEST) || (testMode == MODEL_2_TEST)) {
            if (--modelCycleCount == 0) {
                SetTestMode(NO_TEST);
            }
        }

        // Special INSTANT STOP setting
        if ((powerState == POWER_OFF) && !TestSwitch(SPARE_1_SWITCH) && TestSwitch(INSTANT_STOP_SCE_SWITCH)) {
            fastOpt = !fastOpt;
            (void)printf("Fast = %s\n", (fastOpt ? "TRUE" : "FALSE"));
        }

        // Process emergency off power state
        if (powerState == POWER_EMERGENCY_OFF) {
            if (!TestSwitch(EMERGENCY_OFF_SWITCH)) {
                if (TestSwitch(POWER_SWITCH)) {
                    InitializeSimulator();
                    powerState = POWER_ON;
                    powerDelay = (nodelayOpt ? 0 : powerOnWait);
                    SetLight(POWER_ON_LIGHT, ON);
                    WriteCDPowerStatus(CD_COMMAND_POWER_ON);
                    TimeLog("Power On");
                } else {
                    powerState = POWER_OFF;
                    runState = STOPPED_STATE;
                    ioState = STOPPED_IO_STATE;
                    SetTestMode(NO_TEST);
                    WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                    TimeLog("Power Off");
                }
            }
            goto End_Cycle;

        // Process power off state
        } else if (powerState == POWER_OFF) {
            if (TestSwitch(EMERGENCY_OFF_SWITCH)) {
                powerState = POWER_EMERGENCY_OFF;
                runState = STOPPED_STATE;
                ioState = STOPPED_IO_STATE;
                SetTestMode(NO_TEST);
                WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                TimeLog("Emergency Off");
            } else if (TestSwitch(POWER_SWITCH)) {
                InitializeSimulator();
                powerState = POWER_ON;
                powerDelay = (nodelayOpt ? 0 : powerOnWait);
                SetLight(POWER_ON_LIGHT, ON);
                WriteCDPowerStatus(CD_COMMAND_POWER_ON);
                TimeLog("Power On");
            }
            goto End_Cycle;

        // Process power on state
        } else if (powerState == POWER_ON) {
            if (TestSwitch(EMERGENCY_OFF_SWITCH)) {
                powerState = POWER_EMERGENCY_OFF;
                runState = STOPPED_STATE;
                ioState = STOPPED_IO_STATE;
                SetTestMode(NO_TEST);
                WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                TimeLog("Emergency Off");
            } else if (TestSwitch(POWER_SWITCH)) {
                if (--powerDelay <= 0) {
                    powerState = POWER_READY;
                    SetLight(POWER_READY_LIGHT, ON);
                    WriteCDPowerStatus(CD_COMMAND_POWER_ON);
                    TimeLog("Power Ready");
                }
            } else {
                if (!TestLiveSwitch(RESET_SWITCH)) {
                    powerState = POWER_OFF;
                    runState = STOPPED_STATE;
                    ioState = STOPPED_IO_STATE;
                    SetTestMode(NO_TEST);
                    WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                    TimeLog("Power Off");
                } else {
                    powerState = POWER_SHUTDOWN;
                    runState = STOPPED_STATE;
                    ioState = STOPPED_IO_STATE;
                    SetTestMode(NO_TEST);
                    WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                    TimeLog("Shutdown");
                    kill(getpid(), SIGTERM);
                }
            }
            goto End_Cycle;

        // Process power ready state
        } else if (powerState == POWER_READY) {
            if (TestSwitch(EMERGENCY_OFF_SWITCH)) {
                powerState = POWER_EMERGENCY_OFF;
                runState = STOPPED_STATE;
                ioState = STOPPED_IO_STATE;
                SetTestMode(NO_TEST);
                WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                TimeLog("Emergency Off");
                goto End_Cycle;
            } else if (!TestSwitch(POWER_SWITCH)) {
                if (!TestLiveSwitch(RESET_SWITCH)) {
                    powerState = POWER_OFF;
                    runState = STOPPED_STATE;
                    ioState = STOPPED_IO_STATE;
                    SetTestMode(NO_TEST);
                    WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                    TimeLog("Power Off");
                } else {
                    powerState = POWER_SHUTDOWN;
                    runState = STOPPED_STATE;
                    ioState = STOPPED_IO_STATE;
                    SetTestMode(NO_TEST);
                    WriteCDPowerStatus(CD_COMMAND_POWER_OFF);
                    TimeLog("Shutdown");
                    kill(getpid(), SIGTERM);
                }
                goto End_Cycle;
            }

        // Process power shutdown state
        } else if (powerState == POWER_SHUTDOWN) {
            goto End_Cycle;
        }

        // Process LOAD operation and update INSERT light
        if (readerLoad && (runState == STOPPED_STATE)) {
            readerLoad = FALSE;
            SetTrigger(INSERT_TRIGGER, ON);
            SetTrigger(INSERT_2_TRIGGER, ON);
            ClearMAR();
            ClearSingleMAR(IR1_MAR);
            ClearSingleMAR(OR2_MAR);
            ClearSABR();
            runState = LOAD_STATE;
            BeginIOInstruction(LOAD_IO);
            opCode = RN_OPCODE;
            cycle = insertCycle;
            SetTrigger(MEM_OFLOW_TRIGGER, OFF);
            SetTrigger(STOP_TRIGGER, OFF);
            SetTrigger(DISCN_GATE_TRIGGER, OFF);
            SetTrigger(RSP_GATE_TRIGGER, OFF);
            SetTrigger(RW_CALL_TRIGGER, ON);
            SetTrigger(IO_HOLD_TRIGGER, ON);
            SetTrigger(IO_FLAG_TRIGGER, OFF);
            SetTrigger(IO_SYNC_TRIGGER, OFF);
            SetTrigger(RDR_FEED_TRIGGER, ON);
            if (!readerReady) SetLight(READER_NO_FEED_LIGHT, ON);
            if (cpuModel == 2) {
                SetTrigger(BRCH_TRIGGER, OFF);
                SetTrigger(I_TIME_TRIGGER, OFF);
                SetTrigger(E_TIME_TRIGGER, ON);
            }
            TimeLog("Load");
        }
        SetLight(INSERT_LIGHT, ((runState == INSERT_STATE) || (runState == LOAD_STATE)));

        // Process RESET switch
        if (TestSwitch(RESET_SWITCH) && (((runState == CHECK_STOP_STATE) || (runState == STOPPED_STATE)) ||
                                         TestLiveSwitch(RELEASE_SWITCH))) {
            ResetSimulator();
            TimeLog("Reset");
        }

        // Process DISPLAY MAR switch
        if (TestSwitch(DISPLAY_MAR_SWITCH) && (((runState == STOPPED_STATE) && (cycle == i1Cycle)) || displayMAROpt)) {
            LoadMAR(marSelector);
            switch (marSelector) {
                case OR1_MAR:    TimeLog("Display MAR (OR-1)");   break;
                case OR2_MAR:    TimeLog("Display MAR (OR-2)");   break;
                case OR3_MAR:    TimeLog("Display MAR (OR-3)");   break;
                case PR1_MAR:    TimeLog("Display MAR (PR-1)");   break;
                case PR2_MAR:    TimeLog("Display MAR (PR-2)");   break;
                case PR3_MAR:    TimeLog("Display MAR (PR-3)");   break;
                case OR4_MAR:    TimeLog("Display MAR (OR-4)");   break;
                case OR5_MAR:    TimeLog("Display MAR (OR-5)");   break;
                case CR1_MAR:    TimeLog("Display MAR (CR-1)");   break;
                case IR3_MAR:    TimeLog("Display MAR (IR-3)");   break;
                case IR1_MAR:    TimeLog("Display MAR (IR-1)");   break;
                case IR2_MAR:    TimeLog("Display MAR (IR-2)");   break;
                default:         TimeLog("Display MAR");
            };
        }

        // Process SAVE switch and update SAVE light
        if (TestSwitch(SAVE_SWITCH) && ((runState == STOPPED_STATE) && (cycle == i1Cycle))) {
            LoadMAR(IR1_MAR);
            SaveMAR(PR1_MAR);
            SetTrigger(SAVE_CTRL_TRIGGER, ON);
            SetTrigger(SAVE_2_TRIGGER, ON);
            TimeLog("Save");
        }
        SetLight(SAVE_LIGHT, TestTrigger(SAVE_CTRL_TRIGGER));

        // Process INSERT switch and update INSERT light
        if (TestSwitch(INSERT_SWITCH) && ((runState == STOPPED_STATE) && (cycle == i1Cycle))) {
            SetTrigger(INSERT_TRIGGER, ON);
            SetTrigger(INSERT_2_TRIGGER, ON);
            ClearMAR();
            ClearSingleMAR(IR1_MAR);
            ClearSingleMAR(OR2_MAR);
            ClearSABR();
            runState = INSERT_STATE;
            BeginIOInstruction(INSERT_IO);
            opCode = RN_OPCODE;
            cycle = insertCycle;
            SetTrigger(MEM_OFLOW_TRIGGER, OFF);
            SetTrigger(STOP_TRIGGER, OFF);
            SetTrigger(DISCN_GATE_TRIGGER, OFF);
            SetTrigger(RSP_GATE_TRIGGER, OFF);
            SetTrigger(RW_CALL_TRIGGER, ON);
            SetTrigger(IO_HOLD_TRIGGER, ON);
            SetTrigger(IO_FLAG_TRIGGER, OFF);
            SetTrigger(IO_SYNC_TRIGGER, OFF);
            if (cpuModel == 2) {
                SetTrigger(BRCH_TRIGGER, OFF);
                SetTrigger(I_TIME_TRIGGER, OFF);
                SetTrigger(E_TIME_TRIGGER, ON);
            }
            TimeLog("Insert");
        }
        SetLight(INSERT_LIGHT, ((runState == INSERT_STATE) || (runState == LOAD_STATE)));

        // Process RELEASE switch
        if (TestSwitch(RELEASE_SWITCH)) {
            if (TestLiveSwitch(RESET_SWITCH)) {
                ResetSimulator();
            } else if (ioState == RUNNING_IO_STATE) {
                SetTrigger(INSERT_TRIGGER, OFF);
                SetTrigger(INSERT_2_TRIGGER, OFF);
                runState = SINGLE_INSTRUCTION_STATE;
                ioState = ABORTED_IO_STATE;
                SetTrigger(MEM_OFLOW_TRIGGER, ON);
                TimeLog("Release");
            }
        }

        // Process START switch
        if (TestSwitch(START_SWITCH) && ((runState == STOPPED_STATE)      ||
                                         (runState == SINGLE_CYCLE_STATE) ||
                                         (runState == SINGLE_INSTRUCTION_STATE))) {
            runState = RUNNING_STATE;
            SetTrigger(START_CTRL_TRIGGER, ON);
            TimeLog("Start");
        }

        // Process STOP / SIE switch
        if (TestSwitch(STOP_SIE_SWITCH) && ((runState == STOPPED_STATE)            ||
                                            (runState == SINGLE_CYCLE_STATE)       ||
                                            (runState == SINGLE_INSTRUCTION_STATE) ||
                                            (runState == RUNNING_STATE))) {
            runState = SINGLE_INSTRUCTION_STATE;
            SetTrigger(START_CTRL_TRIGGER, OFF);
            if (lastRunState == RUNNING_STATE) {
                TimeLog("Stop");
            } else {
                TimeLog("Single Instruction");
            }
        }

        // Process INSTANT STOP / SCE switch
        if (TestSwitch(INSTANT_STOP_SCE_SWITCH) && ((runState == STOPPED_STATE)            ||
                                                    (runState == SINGLE_CYCLE_STATE)       ||
                                                    (runState == SINGLE_INSTRUCTION_STATE) ||
                                                    (runState == RUNNING_STATE))) {
            runState = SINGLE_CYCLE_STATE;
            SetTrigger(START_CTRL_TRIGGER, OFF);
            if (lastRunState == RUNNING_STATE) {
                TimeLog("Instant Stop");
            } else {
                TimeLog("Single Cycle");
            }
        }

        // Update PUNCH NO FEED and READER NO FEED lights
        if (punchReady) SetLight(PUNCH_NO_FEED_LIGHT, OFF);
        if (readerReady) SetLight(READER_NO_FEED_LIGHT, OFF);

        // Update AUTOMATIC / MANUAL / CHECK STOP lights
        if (runState == CHECK_STOP_STATE) {
            SetTrigger(RUN_TRIGGER, OFF);
            SetTrigger(START_CTRL_TRIGGER, OFF);
            SetLight(AUTOMATIC_LIGHT, OFF);
            SetLight(MANUAL_LIGHT, ON);
            SetLight(CHECK_STOP_LIGHT, ON);
            WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);

        } else if (runState == STOPPED_STATE) {
            SetTrigger(RUN_TRIGGER, OFF);
            SetTrigger(START_CTRL_TRIGGER, OFF);
            if (cycle == i1Cycle) {    // special case for single cycle
                SetLight(AUTOMATIC_LIGHT, OFF);
                WriteCDRunStatus(CD_COMMAND_MANUAL);
            } else {
                SetLight(AUTOMATIC_LIGHT, ON);
                WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);
            }
            SetLight(MANUAL_LIGHT, ON);
            SetLight(CHECK_STOP_LIGHT, OFF);

        } else if (runState == INSERT_STATE) {
            SetTrigger(RUN_TRIGGER, ON);
            SetLight(AUTOMATIC_LIGHT, ON);
            SetLight(MANUAL_LIGHT, OFF);
            SetLight(CHECK_STOP_LIGHT, OFF);
            WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);

        } else if (runState == LOAD_STATE) {
            SetTrigger(RUN_TRIGGER, ON);
            SetLight(AUTOMATIC_LIGHT, ON);
            SetLight(MANUAL_LIGHT, OFF);
            SetLight(CHECK_STOP_LIGHT, OFF);
            WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);

        } else if (runState == SINGLE_CYCLE_STATE) {
            SetTrigger(RUN_TRIGGER, ON);
            SetLight(AUTOMATIC_LIGHT, ON);
            SetLight(MANUAL_LIGHT, ON);
            SetLight(CHECK_STOP_LIGHT, OFF);
            WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);

        } else if (runState == SINGLE_INSTRUCTION_STATE) {
            SetTrigger(RUN_TRIGGER, ON);
            SetLight(AUTOMATIC_LIGHT, ON);
            SetLight(MANUAL_LIGHT, OFF);
            SetLight(CHECK_STOP_LIGHT, OFF);
            WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);

        } else /* runState == RUNNING_STATE */ {
            SetTrigger(RUN_TRIGGER, ON);
            SetLight(AUTOMATIC_LIGHT, ON);
            SetLight(MANUAL_LIGHT, OFF);
            SetLight(CHECK_STOP_LIGHT, OFF);
            WriteCDRunStatus(CD_COMMAND_NOT_MANUAL);
        }

        // Model 1 cycle transitions
        if (cpuModel == 1) {

            // Transition from E-cycle to I-cycle
            if ((cycle == 1) && (lastCycle != 1)) {
                SetTrigger(I_CYCLE_ENTRY_TRIGGER, ON);
                SetTrigger(I_TIME_TRIGGER, ON);
                SetTrigger(E_TIME_TRIGGER, OFF);
            }

            // Transition from I-cycle to E-cycle
            if ((cycle > 8) && (cycle != 56) && (lastCycle == 8)) {
                SetTrigger(E_CYCLE_ENTRY_TRIGGER, ON);
                SetTrigger(I_TIME_TRIGGER, OFF);
                SetTrigger(E_TIME_TRIGGER, ON);
            }

            // Process control instruction
            if ((cycle == 56) && (lastCycle == 8)) {
                if (sabr.value == 1) {
                    SetTrigger(INCR_TRIGGER, ON);
                    SetTrigger(DECR_TRIGGER, OFF);
                    SetTrigger(PLUS_2_TRIGGER, OFF);
                    SetTrigger(MEM_OFLOW_TRIGGER, OFF);
                    SetTrigger(STOP_TRIGGER, OFF);
                    SetTrigger(DISCN_GATE_TRIGGER, OFF);
                    SetTrigger(RSP_GATE_TRIGGER, OFF);
                    SetTrigger(IO_FLAG_TRIGGER, OFF);
                    SetTrigger(IO_SYNC_TRIGGER, OFF);
                    temp = mars[OR1_MAR].digit00001.value;
                    if (temp == 1) {
                        BeginIOInstruction(SPTY_IO);
                        SetTrigger(IO_HOLD_TRIGGER, ON);
                    } else if (temp == 2) {
                        BeginIOInstruction(RCTY_IO);
                        SetTrigger(IO_HOLD_TRIGGER, ON);
                    } else if (temp == 8) {
                        BeginIOInstruction(TBTY_IO);
                        SetTrigger(IO_HOLD_TRIGGER, ON);
                    } else {
                        (void)printf("Undefined control code: %d\n", temp);
                        runState = CHECK_STOP_STATE;
                    }
                } else {
                    (void)printf("Unsupported I/O device: %d\n", sabr.value);
                    runState = CHECK_STOP_STATE;
                }
            }
        }

        // Save current cycle
        lastCycle = cycle;

        // Process stopped states
        if ((runState == CHECK_STOP_STATE) || (runState == STOPPED_STATE)) {
            goto End_Cycle;
        }

        // Model 1 I-cycle and E-cycle entry
        if (cpuModel == 1) {

            // Process I-Cycle entry
            if (TestTrigger(I_CYCLE_ENTRY_TRIGGER)) {
                SetTrigger(I_CYCLE_ENTRY_TRIGGER, OFF);
                SetTrigger(DIV_1_CYCLE_TRIGGER, OFF);
                SetTrigger(DIV_ADD_TRIGGER, OFF);
                SetTrigger(DIV_LAST_CYC_TRIGGER, OFF);
                SetTrigger(RE_COMP_TRIGGER, OFF);
                SetTrigger(CARRY_IN_TRIGGER, OFF);
                SetTrigger(CARRY_OUT_TRIGGER, OFF);
                SetTrigger(REC_CTRL_TRIGGER, OFF);
                SetTrigger(IA_TRIGGER, OFF);
                SetTrigger(NEXT_IA_TRIGGER, OFF);
                SetTrigger(DIGIT_TRIGGER, OFF);
                SetTrigger(DIV_SIGN_TRIGGER, OFF);
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                SetTrigger(REC_MARK_TRIGGER, OFF);
                SetTrigger(DECR_TRIGGER, OFF);
                SetTrigger(INCR_TRIGGER, ON);
                SetTrigger(PLUS_2_TRIGGER, OFF);
                SetTrigger(BYPASS_TRIGGER, OFF);
                SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
                SetTrigger(OFLO_CORR_TRIGGER, OFF);
                SetTrigger(UNFLO_ZERO_TRIGGER, OFF);
                SetTrigger(FP_EXIT_TRIGGER, OFF);
                SetTrigger(EXP_MODIFY_REQD_TRIGGER, OFF);
                SetTrigger(MULT_CORRECT_TRIGGER, OFF);
                SetTrigger(PE_ZERO_TRIGGER, OFF);
                SetTrigger(SCAN_MINUS_TRIGGER, OFF);
                SetTrigger(SCAN_Q_EXIT_TRIGGER, OFF);
                SetTrigger(D_GT_99_TRIGGER, OFF);
                SetTrigger(CNTR_COMP_TRIGGER, OFF);
                SetTrigger(HI_ORDER_ZERO_TRIGGER, OFF);
                SetTrigger(NORM_SHIFT_R_TRIGGER, OFF);
                SetTrigger(SIG_DIGIT_TRIGGER, OFF);
                SetTrigger(FORCE_FLAG_1_TRIGGER, OFF);
                SetTrigger(HP_AUX_TRIGGER, OFF);
                SetTrigger(L1_MODULO_TRIGGER, OFF);
                SetTrigger(L2_MODULO_TRIGGER, OFF);
                SetTrigger(SCAN_Q_TRIGGER, OFF);
                ClearMQR();
                ClearSABR();
            }

            // Process E-Cycle entry
            if (TestTrigger(E_CYCLE_ENTRY_TRIGGER)) {
                SetTrigger(E_CYCLE_ENTRY_TRIGGER, OFF);

                if ((opCode == A_OPCODE)    || (opCode == AM_OPCODE)   || (opCode == S_OPCODE)    || (opCode == SM_OPCODE)   ||
                    (opCode == C_OPCODE)    || (opCode == CM_OPCODE)   || (opCode == D_OPCODE)    || (opCode == DM_OPCODE)   ||
                    (opCode == TF_OPCODE)   || (opCode == TFM_OPCODE)  || (opCode == TNS_OPCODE)  || (opCode == TNF_OPCODE)  ||
                    (opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE) ||
                    (opCode == FSL_OPCODE)  || (opCode == FSR_OPCODE)  || (opCode == TFL_OPCODE)) {
                    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                }

                if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || (opCode == FDIV_OPCODE)) {
                    SetTrigger(DIV_1_CYCLE_TRIGGER, ON);
                }

                if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE)) {
                    fpMode = FP_EXP_COMPARE;

                } else if ((opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) {
                    fpMode = FP_EXP_ADD;

                } else if (opCode == FSR_OPCODE) {
                    fpMode = FP_FSR_TRANSMIT;

                } else if (opCode == FSL_OPCODE) {
                    fpMode = FP_FSL_SCAN;
                }

                if ((opCode == BT_OPCODE)   || (opCode == BTM_OPCODE)  || (opCode == A_OPCODE)    || (opCode == AM_OPCODE)   ||
                    (opCode == S_OPCODE)    || (opCode == SM_OPCODE)   || (opCode == C_OPCODE)    || (opCode == CM_OPCODE)   ||
                    (opCode == M_OPCODE)    || (opCode == MM_OPCODE)   || (opCode == D_OPCODE)    || (opCode == DM_OPCODE)   ||
                    (opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE) ||
                    (opCode == FSL_OPCODE)  || (opCode == FSR_OPCODE)  || (opCode == BTFL_OPCODE)) {
                    SetTrigger(INCR_TRIGGER, OFF);
                    SetTrigger(DECR_TRIGGER, ON);
                    SetTrigger(PLUS_2_TRIGGER, OFF);

                } else if ((opCode == DN_OPCODE) || (opCode == RN_OPCODE) || (opCode == RA_OPCODE) ||
                           (opCode == WN_OPCODE) || (opCode == WA_OPCODE)) {
                    SetTrigger(INCR_TRIGGER, ON);
                    SetTrigger(DECR_TRIGGER, OFF);
                    SetTrigger(PLUS_2_TRIGGER, OFF);
                }

                if ((opCode == A_OPCODE)    || (opCode == AM_OPCODE)   || (opCode == S_OPCODE)    || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE)    || (opCode == CM_OPCODE)   || (opCode == D_OPCODE)    || (opCode == DM_OPCODE) ||
                    (opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) {
                    SetTrigger(HP_TRIGGER, ON);
                    SetTrigger(EZ_TRIGGER, ON);
                }

                if ((opCode == S_OPCODE)    || (opCode == SM_OPCODE)   || (opCode == C_OPCODE) || (opCode == CM_OPCODE) ||
                    (opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FDIV_OPCODE)) {
                    SetTrigger(TC_1_TRIGGER, OFF);
                }

                if (opCode == TNF_OPCODE) {
                    SetTrigger(TC_1_TRIGGER, OFF);
                }

                if ((opCode == DN_OPCODE) || (opCode == RN_OPCODE) || (opCode == RA_OPCODE) || (opCode == WN_OPCODE) ||
                    (opCode == WA_OPCODE)) {
                    SetTrigger(MEM_OFLOW_TRIGGER, OFF);
                    SetTrigger(STOP_TRIGGER, OFF);
                    SetTrigger(DISCN_GATE_TRIGGER, OFF);
                    SetTrigger(RSP_GATE_TRIGGER, OFF);
                    SetTrigger(RW_CALL_TRIGGER, ON);
                    SetTrigger(IO_FLAG_TRIGGER, OFF);
                    SetTrigger(IO_SYNC_TRIGGER, OFF);

                    if (sabr.value == 1) {
                        if (opCode == DN_OPCODE) {
                            BeginIOInstruction(DNTY_IO);
                        } else if (opCode == RN_OPCODE) {
                            BeginIOInstruction(RNTY_IO);
                            SetTrigger(IO_HOLD_TRIGGER, ON);
                        } else if (opCode == RA_OPCODE) {
                            BeginIOInstruction(RATY_IO);
                            SetTrigger(IO_HOLD_TRIGGER, ON);
                        } else if (opCode == WN_OPCODE) {
                            BeginIOInstruction(WNTY_IO);
                        } else /* opCode == WA_OPCODE */ {
                            BeginIOInstruction(WATY_IO);
                        }

                    } else if (sabr.value == 4) {
                        if (opCode == DN_OPCODE) {
                            BeginIOInstruction(DNCD_IO);
                            SetTrigger(PCH_FEED_TRIGGER, ON);
                            if (!punchReady) SetLight(PUNCH_NO_FEED_LIGHT, ON);
                        } else if (opCode == WN_OPCODE) {
                            BeginIOInstruction(WNCD_IO);
                            SetTrigger(PCH_FEED_TRIGGER, ON);
                            if (!punchReady) SetLight(PUNCH_NO_FEED_LIGHT, ON);
                        } else if (opCode == WA_OPCODE) {
                            BeginIOInstruction(WACD_IO);
                            SetTrigger(PCH_FEED_TRIGGER, ON);
                            if (!punchReady) SetLight(PUNCH_NO_FEED_LIGHT, ON);
                        } else {
                            (void)printf("Unsupported I/O operation: %d\n", sabr.value);
                            runState = CHECK_STOP_STATE;
                        }

                    } else if (sabr.value == 5) {
                        if (opCode == RN_OPCODE) {
                            BeginIOInstruction(RNCD_IO);
                            SetTrigger(IO_HOLD_TRIGGER, ON);
                            SetTrigger(RDR_FEED_TRIGGER, ON);
                            if (!readerReady) SetLight(READER_NO_FEED_LIGHT, ON);
                        } else if (opCode == RA_OPCODE) {
                            BeginIOInstruction(RACD_IO);
                            SetTrigger(IO_HOLD_TRIGGER, ON);
                            SetTrigger(RDR_FEED_TRIGGER, ON);
                            if (!readerReady) SetLight(READER_NO_FEED_LIGHT, ON);
                        } else {
                            (void)printf("Unsupported I/O operation: %d\n", sabr.value);
                            runState = CHECK_STOP_STATE;
                        }

                    } else {
                        (void)printf("Unsupported I/O device: %d\n", sabr.value);
                        runState = CHECK_STOP_STATE;
                    }
                }
            }
        }

        // Process I/O wait and hold
        if (ioState != STOPPED_IO_STATE) {
            if ((runState != SINGLE_CYCLE_STATE) && (ioWait > 0) && (--ioWait > 0)) goto End_Cycle;

            if (cpuModel == 1) {
                if ((cycle == 30) && ((ioType == DNCD_IO) || (ioType == WNCD_IO) || (ioType == WACD_IO)) && punchBusy)
                    goto End_Cycle;
                if (TestTrigger(IO_HOLD_TRIGGER)) {
                    if ((ioState == RUNNING_IO_STATE) &&
                        ((ioType == INSERT_IO) || (ioType == RNTY_IO) || (ioType == RATY_IO)) && !ReadTYAvail()) {
                        goto End_Cycle;
                    } else if (((ioType == LOAD_IO) || (ioType == RNCD_IO) || (ioType == RACD_IO)) && !ReadCDAvail()) {
                        goto End_Cycle;
                    }
                    SetTrigger(IO_HOLD_TRIGGER, OFF);
                    if (cycle != 56) {
                        SetTrigger(RSP_GATE_TRIGGER, ON);
                        SetTrigger(IO_SYNC_TRIGGER, ON);
                        SetTrigger(RSP_GATE_TRIGGER, OFF);
                    } else {
                        SetTrigger(DISCN_GATE_TRIGGER, ON);
                        SetTrigger(IO_EXIT_TRIGGER, ON);
                        SetTrigger(DISCN_GATE_TRIGGER, OFF);
                    }
                }
            }

            if (cpuModel == 2) {
                if ((cycle == E2_CYCLE_MODEL_2) && ((ioType == DNCD_IO) || (ioType == WNCD_IO) || (ioType == WACD_IO)) &&
                    punchBusy)
                    goto End_Cycle;
                if (TestTrigger(IO_HOLD_TRIGGER)) {
                    if ((ioState == RUNNING_IO_STATE) &&
                        ((ioType == INSERT_IO) || (ioType == RNTY_IO) || (ioType == RATY_IO)) && !ReadTYAvail()) {
                        goto End_Cycle;
                    } else if (((ioType == LOAD_IO) || (ioType == RNCD_IO) || (ioType == RACD_IO)) && !ReadCDAvail()) {
                        goto End_Cycle;
                    }
                    SetTrigger(IO_HOLD_TRIGGER, OFF);
                    if ((ioType != SPTY_IO) && (ioType != RCTY_IO) && (ioType != TBTY_IO)) {
                        SetTrigger(RSP_GATE_TRIGGER, ON);
                        SetTrigger(IO_SYNC_TRIGGER, ON);
                        SetTrigger(RSP_GATE_TRIGGER, OFF);
                    } else {                            // control (K) operations
                        SetTrigger(DISCN_GATE_TRIGGER, ON);
                        SetTrigger(IO_EXIT_TRIGGER, ON);
                        SetTrigger(DISCN_GATE_TRIGGER, OFF);
                    }
                }
            }
        }

        // Toggle A-ADV trigger
        SetTrigger(A_ADV_TRIGGER, !TestTrigger(A_ADV_TRIGGER));

        // Execute one cycle
        switch (cycle) {

            // Model 1 cycles

            case 1:    // I-1  <=  H, NOP

                // Instructions must start on even address within MEMORY_SIZE
                if (!ValidEvenAddress(mars[IR1_MAR].value)) {
                    (void)printf("Invalid instruction address: %x%x%x%x%x\n", mars[IR1_MAR].digit10000.value,
                                 mars[IR1_MAR].digit01000.value, mars[IR1_MAR].digit00100.value,
                                 mars[IR1_MAR].digit00010.value, mars[IR1_MAR].digit00001.value);
                    runState = CHECK_STOP_STATE;
                    break;
                }

                // Read and process opcode (O0 & O1)
                if (!ReadPairMemory(IR1_MAR, EVEN)) break;
                IncrementMAR(IR1_MAR, 2);
                SetOpR(mbr.digitEven.value, mbr.digitOdd.value);
                opCode = opr.value;

                // Set auxiliary triggers
                SetTrigger(TC_1_TRIGGER, ON);
                SetTrigger(STOP_TRIGGER, OFF);
                SetTrigger(IO_EXIT_TRIGGER, OFF);

                // Clear registers
                ClearSingleMAR(OR1_MAR);
                ClearSingleMAR(OR2_MAR);
                ClearSingleMAR(OR3_MAR);

                // Set next cycle
                cycle = 2;
                break;

            case 2:    // I-2

                // Read and process P field (P2 & P3)
                if (!ReadPairMemory(IR1_MAR, EVEN)) break;
                IncrementMAR(IR1_MAR, 2);
                SetDR(mbr.digitEven.value, mbr.digitOdd.value);
                SetDigit(&mars[OR2_MAR].digit10000, dr.digit10.value);
                CopyDigit(&mars[OR3_MAR].digit10000, &mars[OR2_MAR].digit10000);
                SetDigit(&mars[OR2_MAR].digit01000, dr.digit01.value);
                CopyDigit(&mars[OR3_MAR].digit01000, &mars[OR2_MAR].digit01000);

                // Set auxiliary triggers
                SetTrigger(BRCH_TRIGGER, OFF);

                // Set next cycle
                cycle = 3;
                break;

            case 3:    // I-3

                // Read and process P field (P4 & P5)
                if (!ReadPairMemory(IR1_MAR, EVEN)) break;
                IncrementMAR(IR1_MAR, 2);
                SetDR(mbr.digitEven.value, mbr.digitOdd.value);
                SetDigit(&mars[OR2_MAR].digit00100, dr.digit10.value);
                CopyDigit(&mars[OR3_MAR].digit00100, &mars[OR2_MAR].digit00100);
                SetDigit(&mars[OR2_MAR].digit00010, dr.digit01.value);
                CopyDigit(&mars[OR3_MAR].digit00010, &mars[OR2_MAR].digit00010);

                // Set next cycle
                cycle = 4;
                break;

            case 4:    // I-4

                // Read and process P field (P6)
                if (!ReadMemory(IR1_MAR)) break;
                IncrementMAR(IR1_MAR, 1);
                SetTrigger(P_Q_TRIGGER, ON);
                if (mdr.digit.flag && opPIndirects[opCode]) {
                    SetTrigger(IA_TRIGGER, ON);
                    SetTrigger(I_TIME_TRIGGER, OFF);
                }
                SetDR(0, mdr.digit.value);
                SetDigit(&mars[OR2_MAR].digit00001, dr.digit01.value);
                CopyDigit(&mars[OR3_MAR].digit00001, &mars[OR2_MAR].digit00001);
                if ((mars[OR2_MAR].digit10000.value <= 9) && (mars[OR2_MAR].digit01000.value <= 9) &&
                    (mars[OR2_MAR].digit00100.value <= 9) && (mars[OR2_MAR].digit00010.value <= 9) &&
                    (mars[OR2_MAR].digit00001.value <= 9)) {
                    mars[OR2_MAR].value = 10000 * mars[OR2_MAR].digit10000.value +
                                           1000 * mars[OR2_MAR].digit01000.value +
                                            100 * mars[OR2_MAR].digit00100.value +
                                             10 * mars[OR2_MAR].digit00010.value +
                                                  mars[OR2_MAR].digit00001.value;
                    mars[OR3_MAR].value = mars[OR2_MAR].value;
                } else {
                    mars[OR2_MAR].value = -1;
                    mars[OR3_MAR].value = -1;
                }

                // Set next cycle
                if (!TestTrigger(IA_TRIGGER)) {
                    cycle = 5;
                } else {
                    cycle = 46;
                }
                break;

            case 5:    // I-5

                // Read and process Q field (Q7)
                if (!ReadMemory(IR1_MAR)) break;
                IncrementMAR(IR1_MAR, 2);
                SetDR(0, mdr.digit.value);
                if (opr.digit10.value != 1) {
                    SetDigit(&mars[OR1_MAR].digit10000, dr.digit01.value);
                    CopyDigit(&mars[PR1_MAR].digit10000, &mars[OR1_MAR].digit10000);
                }

                // Set next cycle
                cycle = 6;
                break;

            case 6:    // I-6

                // Read and process Q field (Q8 & Q9)
                if (!ReadPairMemory(IR1_MAR, ODD)) break;
                IncrementMAR(IR1_MAR, 2);
                SetDR(mbr.digitEven.value, mbr.digitOdd.value);
                if ((opCode == K_OPCODE)  || (opCode == DN_OPCODE) || (opCode == RN_OPCODE) || (opCode == RA_OPCODE) ||
                    (opCode == WN_OPCODE) || (opCode == WA_OPCODE) || (opCode == BI_OPCODE) || (opCode == BNI_OPCODE)) {
                    SetSABR(dr.digit10.value, dr.digit01.value);
                }
                if (opr.digit10.value != 1) {
                    SetDigit(&mars[OR1_MAR].digit01000, dr.digit10.value);
                    CopyDigit(&mars[PR1_MAR].digit01000, &mars[OR1_MAR].digit01000);
                    SetDigit(&mars[OR1_MAR].digit00100, dr.digit01.value);
                    CopyDigit(&mars[PR1_MAR].digit00100, &mars[OR1_MAR].digit00100);
                }

                // Set next cycle
                cycle = 7;
                break;

            case 7:    // I-7

                // Read and process Q field (Q10 & Q11)
                if (!ReadPairMemory(IR1_MAR, ODD)) break;
                IncrementMAR(IR1_MAR, 1);
                SetTrigger(P_Q_TRIGGER, OFF);
                if (mbr.digitOdd.flag && opQIndirects[opCode]) {
                    SetTrigger(IA_TRIGGER, ON);
                    SetTrigger(I_TIME_TRIGGER, OFF);
                }
                SetDR(mbr.digitEven.value, mbr.digitOdd.value);
                if (opr.digit10.value != 1) {
                    SetDigit(&mars[OR1_MAR].digit00010, dr.digit10.value);
                    CopyDigit(&mars[PR1_MAR].digit00010, &mars[OR1_MAR].digit00010);
                    SetDigit(&mars[OR1_MAR].digit00001, dr.digit01.value);
                    CopyDigit(&mars[PR1_MAR].digit00001, &mars[OR1_MAR].digit00001);
                    if ((mars[OR1_MAR].digit10000.value <= 9) && (mars[OR1_MAR].digit01000.value <= 9) &&
                        (mars[OR1_MAR].digit00100.value <= 9) && (mars[OR1_MAR].digit00010.value <= 9) &&
                        (mars[OR1_MAR].digit00001.value <= 9)) {
                        mars[OR1_MAR].value = 10000 * mars[OR1_MAR].digit10000.value +
                                               1000 * mars[OR1_MAR].digit01000.value +
                                                100 * mars[OR1_MAR].digit00100.value +
                                                 10 * mars[OR1_MAR].digit00010.value +
                                                      mars[OR1_MAR].digit00001.value;
                        mars[PR1_MAR].value = mars[OR1_MAR].value;
                    } else {
                        mars[OR1_MAR].value = -1;
                        mars[PR1_MAR].value = -1;
                    }
                }

                // Set auxiliary triggers
                if ((opCode == BI_OPCODE) || (opCode == BNI_OPCODE)) {
                    SetTrigger(BRCH_TRIGGER, TestBranch(sabr.value));
                }

                // Set next cycle
                if (!TestTrigger(IA_TRIGGER)) {
                    cycle = 8;
                } else {
                    cycle = 47;
                }
                break;

            case 8:    // I-8

                // Use address of Q11 digit for immediate instructions
                if (opr.digit10.value == 1) {
                    SaveMAR(OR1_MAR);
                    SaveMAR(PR1_MAR);
                }

                // Set next cycle
                if ((opr.value >= 0) && (opCycles[opCode] != 0)) {
                    if (((opCode == BI_OPCODE)  && !TestTrigger(BRCH_TRIGGER)) ||
                        ((opCode == BNI_OPCODE) && TestTrigger(BRCH_TRIGGER))) {
                        cycle = 1;
                    } else if (opCode == H_OPCODE) {
                        cycle = 1;
                        runState = STOPPED_STATE;
                        TimeLog("Halt");
                    } else {
                        cycle = opCycles[opCode];
                    }

                } else {
                    cycle = 1;
                    if (opCode != -1) {
                        (void)printf("Invalid opcode: %d\n", opCode);
                    } else {
                        (void)printf("Invalid opcode: 0x%X%X\n", opr.digit10.value, opr.digit01.value);
                    }
                    runState = CHECK_STOP_STATE;
                }
                break;

            case 9:    // T-1

                (void)printf("Unused cycle: T-1\n");
                runState = CHECK_STOP_STATE;
                break;

            case 10:    // T-2

                (void)printf("Unused cycle: T-2\n");
                runState = CHECK_STOP_STATE;
                break;

            case 11:    // E-11  <=  A, AM, C, CM, D, DM, FADD, FDIV, FMUL, FSUB, S, SM

                // Read a Q field digit
                if (!ReadMemory(OR1_MAR)) break;
                IncrementMAR(OR1_MAR, -1);
                SetDR(0, mdr.digit.value);

                // Process operation
                if ((opCode == A_OPCODE) || (opCode == AM_OPCODE) || (opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }
                    if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                        if ((opCode == A_OPCODE) || (opCode == AM_OPCODE)) {
                            SetTrigger(TC_1_TRIGGER, OFF);
                        } else if ((opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                               (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                            SetTrigger(TC_1_TRIGGER, ON);
                        }
                    }
                    if ((mdr.digit.value != 0) && ((opCode == C_OPCODE) || (opCode == CM_OPCODE))) {
                        SetTrigger(DIGIT_TRIGGER, ON);
                    }

                } else if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_DIVIDE))) {
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }
                    if (TestTrigger(DIV_ADD_TRIGGER)) {
                        SetTrigger(TC_1_TRIGGER, ON);
                        if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER) && TestTrigger(DIV_LAST_CYC_TRIGGER)) {
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                    } else {
                        SetTrigger(TC_1_TRIGGER, OFF);
                    }

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE)) {
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    if ((fpMode == FP_FRACTION_ADD) && TestTrigger(SCAN_Q_TRIGGER)) {
                        if (mdr.digit.flag) {
                            SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && TestTrigger(SCAN_MINUS_TRIGGER)) {
                            SetTrigger(TC_1_TRIGGER, !TestTrigger(TC_1_TRIGGER));
                        }
                    } else {
                        if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        }
                        if (fpMode == FP_EXP_COMPARE) {
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SaveMAR(OR4_MAR);
                                if (mdr.digit.flag) {
                                    SetTrigger(TC_1_TRIGGER, ON);
                                }
                            }
                        } else if (fpMode == FP_FRACTION_ADD) {
                            if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(TC_1_TRIGGER, (opCode == FSUB_OPCODE) ? ON : OFF);
                            }
                        }
                    }

                } else if ((opCode == FMUL_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_ADD))) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        ClearSingleMAR(OR4_MAR);
                        ClearSingleMAR(OR5_MAR);
                        ClearSingleMAR(PR2_MAR);
                        ClearSingleMAR(PR3_MAR);
                    }
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }
                    if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                        SetTrigger(TC_1_TRIGGER, (opCode == FMUL_OPCODE) ? OFF : ON);
                    }

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_FRACTION_COMPARE)) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SaveMAR(OR4_MAR);
                    }
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }
                }

                // Set next cycle
                cycle = 12;
                break;

            case 12:    // E-12

                // Read a P field digit
                if (!ReadMemory(OR2_MAR)) break;
                SaveMAR(OR2_MAR);

                // Process operation
                if ((opCode == A_OPCODE) || (opCode == AM_OPCODE) || (opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                    if (TestTrigger(RE_COMP_TRIGGER)) {
                        SetDR(0, mdr.digit.value);
                    }
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_2_TRIGGER, ON);
                    }
                    if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                        SetTrigger(TC_1_TRIGGER, !TestTrigger(TC_1_TRIGGER));
                        SetTrigger(HP_TRIGGER, OFF);
                    }
                    if (TestTrigger(FIRST_CYCLE_TRIGGER) &&
                        (!TestTrigger(TC_1_TRIGGER) || TestTrigger(RE_COMP_TRIGGER))) {
                        SetTrigger(CARRY_IN_TRIGGER, ON);
                    }
                    if ((mdr.digit.value != 0) && ((opCode == C_OPCODE) || (opCode == CM_OPCODE))) {
                        SetTrigger(DIGIT_TRIGGER, ON);
                    }

                } else if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_DIVIDE))) {
                    if (TestTrigger(DIV_ADD_TRIGGER)) {
                        if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                            SetTrigger(FIELD_MK_2_TRIGGER, ON);
                        }
                    } else {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                            if ((opCode != FDIV_OPCODE) &&
                                mdr.digit.flag && TestTrigger(DIV_LAST_CYC_TRIGGER)) {
                                SetTrigger(DIV_SIGN_TRIGGER, ON);
                                SetTrigger(HP_TRIGGER, OFF);
                            }
                        }
                    }

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) ||
                           ((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_MODIFY))) {
                    if (fpMode == FP_EXP_COMPARE) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SaveMAR(OR5_MAR);
                            if (mdr.digit.flag) {
                                SetTrigger(TC_1_TRIGGER, !TestTrigger(TC_1_TRIGGER));
                                SetTrigger(HP_TRIGGER, OFF);
                            }
                            if (!TestTrigger(TC_1_TRIGGER)) {
                                SetTrigger(CARRY_IN_TRIGGER, ON);
                            }
                        } else {
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_2_TRIGGER, ON);
                            }
                        }
                    } else if ((fpMode == FP_FRACTION_ADD) || (fpMode == FP_EXP_MODIFY)) {
                        if ((fpMode == FP_FRACTION_ADD) && TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SaveMAR(OR3_MAR);
                        }
                        if (TestTrigger(RE_COMP_TRIGGER)) {
                            SetDR(0, mdr.digit.value);
                        }
                        if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SetTrigger(FIELD_MK_2_TRIGGER, ON);
                        }
                        if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) &&
                            !((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_MODIFY) &&
                              TestTrigger(OFLO_CORR_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER))) {
                            SetTrigger(TC_1_TRIGGER, !TestTrigger(TC_1_TRIGGER));
                            SetTrigger(HP_TRIGGER, OFF);
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) &&
                            (!TestTrigger(TC_1_TRIGGER) || TestTrigger(RE_COMP_TRIGGER))) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                        }
                    }

                } else if ((opCode == FMUL_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_ADD))) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SaveMAR(OR5_MAR);
                    }

                    if (opCode == FMUL_OPCODE) {
                        if (!TestTrigger(RE_COMP_TRIGGER)) {
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(PE_ZERO_TRIGGER, ON);
                            }
                            if (mdr.digit.value != 0) {
                                SetTrigger(PE_ZERO_TRIGGER, OFF);
                            }
                        }
                    }

                    if (TestTrigger(RE_COMP_TRIGGER)) {
                        SetDR(0, mdr.digit.value);
                    }
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_2_TRIGGER, ON);
                    }
                    if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                        SetTrigger(TC_1_TRIGGER, !TestTrigger(TC_1_TRIGGER));
                        SetTrigger(HP_TRIGGER, OFF);
                    }
                    if (TestTrigger(FIRST_CYCLE_TRIGGER) &&
                        (!TestTrigger(TC_1_TRIGGER) || TestTrigger(RE_COMP_TRIGGER))) {
                        SetTrigger(CARRY_IN_TRIGGER, ON);
                    }

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_FRACTION_COMPARE)) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(CARRY_IN_TRIGGER, ON);
                    } else {
                        if (mdr.digit.flag) {
                            SetTrigger(FIELD_MK_2_TRIGGER, ON);
                        }
                    }
                }

                // Set next cycle
                if (((opCode == C_OPCODE) || (opCode == CM_OPCODE)) && !TestTrigger(FIRST_CYCLE_TRIGGER) &&
                    TestTrigger(DIGIT_TRIGGER) && TestTrigger(TC_1_TRIGGER)) {
                    SetTrigger(EZ_TRIGGER, OFF);
                    cycle = 1;

                } else {
                    cycle = 13;
                }
                break;

            case 13:    // E-13

                // Process operation
                if ((opCode == A_OPCODE) || (opCode == AM_OPCODE) || (opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                    if (dr.digit01.value <= 9) {
                        if (TestTrigger(TC_1_TRIGGER)) {
                            temp = dr.digit01.value;
                        } else {
                            temp = 9 - dr.digit01.value;
                        }
                    } else if (dr.digit01.value == RECORD_MARK) {
                        if (TestTrigger(TC_1_TRIGGER)) {
                            temp = 0;
                        } else {
                            temp = 9;
                        }
                    } else {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                    if (TestTrigger(RE_COMP_TRIGGER)) {
                        temp2 = 0;
                    } else {
                        if (mdr.digit.value <= 9) {
                            temp2 = mdr.digit.value;
                        } else {
                            SetTrigger(MAR_CHK_TRIGGER, ON);
                            break;
                        }
                    }
                    SetMAR(MAR_MAR, 300 + 10 * temp2 + (temp + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                    if (!ReadMemory(MAR_MAR)) break;
                    if (mdr.digit.flag || ((temp == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                        SetTrigger(CARRY_OUT_TRIGGER, ON);
                    }
                    SetTrigger(CARRY_IN_TRIGGER, OFF);
                    if ((opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                        if (!TestTrigger(CARRY_OUT_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER)) {
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                    } else {
                        if (!TestTrigger(TC_1_TRIGGER)      && !TestTrigger(CARRY_OUT_TRIGGER) &&
                            TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                            SetTrigger(REC_CTRL_TRIGGER, ON);
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                    }
                    if ((opCode != C_OPCODE) && (opCode != CM_OPCODE)) {
                        if (TestTrigger(TC_1_TRIGGER)       && TestTrigger(CARRY_OUT_TRIGGER) &&
                            TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(REC_CTRL_TRIGGER)) {
                            SetTrigger(ARITH_CHK_TRIGGER, ON);
                        }
                    }
                    if (!TestTrigger(FIELD_MK_1_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER) &&
                        !TestTrigger(RE_COMP_TRIGGER)) {
                        SetTrigger(ARITH_CHK_TRIGGER, ON);
                    }
                    if (mdr.digit.value != 0) {
                        SetTrigger(EZ_TRIGGER, OFF);
                    }
                    ClearDR();

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) ||
                           ((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_MODIFY))) {
                    if (dr.digit01.value <= 9) {
                        temp = TestTrigger(TC_1_TRIGGER) ? dr.digit01.value : (9 - dr.digit01.value);
                    } else if (dr.digit01.value == RECORD_MARK) {
                        temp = TestTrigger(TC_1_TRIGGER) ? 0 : 9;
                    } else {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                    if (fpMode == FP_EXP_COMPARE) {
                        if (mdr.digit.value > 9) {
                            SetTrigger(MAR_CHK_TRIGGER, ON);
                            break;
                        }
                        temp2 = mdr.digit.value;
                        SetMAR(MAR_MAR, 300 + 10 * temp2 + (temp + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                        if (!ReadMemory(MAR_MAR)) break;
                        if (mdr.digit.flag || ((temp == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                            SetTrigger(CARRY_OUT_TRIGGER, ON);
                        }
                        SetTrigger(CARRY_IN_TRIGGER, OFF);
                        if (!TestTrigger(CARRY_OUT_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER) &&
                            !TestTrigger(TC_1_TRIGGER)) {
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                        if (mdr.digit.value != 0) {
                            SetTrigger(EZ_TRIGGER, OFF);
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SetDigit(&mars[CR1_MAR].digit00001, mdr.digit.value);
                        } else {
                            SetDigit(&mars[CR1_MAR].digit00010, mdr.digit.value);
                            SetDigit(&mars[CR1_MAR].digit00100, 0);
                            SetDigit(&mars[CR1_MAR].digit01000, 0);
                            SetDigit(&mars[CR1_MAR].digit10000, 0);
                            mars[CR1_MAR].value = 10000 * mars[CR1_MAR].digit10000.value +
                                                    1000 * mars[CR1_MAR].digit01000.value +
                                                     100 * mars[CR1_MAR].digit00100.value +
                                                      10 * mars[CR1_MAR].digit00010.value +
                                                           mars[CR1_MAR].digit00001.value;
                        }
                        ClearDR();

                    } else if ((fpMode == FP_FRACTION_ADD) || (fpMode == FP_EXP_MODIFY)) {
                        if (TestTrigger(RE_COMP_TRIGGER)) {
                            temp2 = 0;
                        } else {
                            if (mdr.digit.value > 9) {
                                SetTrigger(MAR_CHK_TRIGGER, ON);
                                break;
                            }
                            temp2 = mdr.digit.value;
                        }
                        SetMAR(MAR_MAR, 300 + 10 * temp2 + (temp + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                        if (!ReadMemory(MAR_MAR)) break;
                        if (mdr.digit.flag || ((temp == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                            SetTrigger(CARRY_OUT_TRIGGER, ON);
                        }
                        SetTrigger(CARRY_IN_TRIGGER, OFF);
                        if (!((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_MODIFY) &&
                              TestTrigger(OFLO_CORR_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER)) &&
                            !TestTrigger(TC_1_TRIGGER)       && !TestTrigger(CARRY_OUT_TRIGGER)       &&
                            TestTrigger(FIELD_MK_2_TRIGGER)  && !TestTrigger(RE_COMP_TRIGGER)) {
                            SetTrigger(REC_CTRL_TRIGGER, ON);
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                        if (TestTrigger(TC_1_TRIGGER)       && TestTrigger(CARRY_OUT_TRIGGER) &&
                            TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(REC_CTRL_TRIGGER)) {
                            SetTrigger(ARITH_CHK_TRIGGER, ON);
                        }
                        if (!TestTrigger(FIELD_MK_1_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER) &&
                            !TestTrigger(RE_COMP_TRIGGER)) {
                            SetTrigger(ARITH_CHK_TRIGGER, ON);
                        }
                        if (mdr.digit.value != 0) {
                            SetTrigger(EZ_TRIGGER, OFF);
                        }
                        ClearDR();
                    }

                } else if ((opCode == FMUL_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_EXP_ADD))) {
                    if (dr.digit01.value <= 9) {
                        temp = TestTrigger(TC_1_TRIGGER) ? dr.digit01.value : (9 - dr.digit01.value);
                    } else if (dr.digit01.value == RECORD_MARK) {
                        temp = TestTrigger(TC_1_TRIGGER) ? 0 : 9;
                    } else {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                    if (TestTrigger(RE_COMP_TRIGGER)) {
                        temp2 = 0;
                    } else {
                        if (mdr.digit.value > 9) {
                            SetTrigger(MAR_CHK_TRIGGER, ON);
                            break;
                        }
                        temp2 = mdr.digit.value;
                    }
                    SetMAR(MAR_MAR, 300 + 10 * temp2 + (temp + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                    if (!ReadMemory(MAR_MAR)) break;
                    if (mdr.digit.flag || ((temp == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                        SetTrigger(CARRY_OUT_TRIGGER, ON);
                    }
                    SetTrigger(CARRY_IN_TRIGGER, OFF);
                    if (!((opCode == FMUL_OPCODE) && (fpMode == FP_EXP_MODIFY) &&
                          TestTrigger(OFLO_CORR_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER)) &&
                        !TestTrigger(TC_1_TRIGGER)       && !TestTrigger(CARRY_OUT_TRIGGER)       &&
                        TestTrigger(FIELD_MK_2_TRIGGER)  && !TestTrigger(RE_COMP_TRIGGER)) {
                        SetTrigger(REC_CTRL_TRIGGER, ON);
                        SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                    }
                    if (TestTrigger(TC_1_TRIGGER)       && TestTrigger(CARRY_OUT_TRIGGER) &&
                        TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(REC_CTRL_TRIGGER)) {
                        SetTrigger(ARITH_CHK_TRIGGER, ON);
                    }
                    if (!TestTrigger(FIELD_MK_1_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                        SetTrigger(ARITH_CHK_TRIGGER, ON);
                    }
                    if (mdr.digit.value != 0) {
                        SetTrigger(EZ_TRIGGER, OFF);
                    }
                    ClearDR();

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_FRACTION_COMPARE)) {
                    if (dr.digit01.value <= 9) {
                        temp = TestTrigger(TC_1_TRIGGER) ? dr.digit01.value : (9 - dr.digit01.value);
                    } else if (dr.digit01.value == RECORD_MARK) {
                        temp = TestTrigger(TC_1_TRIGGER) ? 0 : 9;
                    } else {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                    if (mdr.digit.value > 9) {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                    temp2 = mdr.digit.value;
                    SetMAR(MAR_MAR, 300 + 10 * temp2 + (temp + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                    if (!ReadMemory(MAR_MAR)) break;
                    if (mdr.digit.flag || ((temp == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                        SetTrigger(CARRY_OUT_TRIGGER, ON);
                    }
                    SetTrigger(CARRY_IN_TRIGGER, OFF);
                    if (!TestTrigger(CARRY_OUT_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(TC_1_TRIGGER)) {
                        SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                    }
                    if (mdr.digit.value != 0) {
                        SetTrigger(EZ_TRIGGER, OFF);
                    }
                    ClearDR();

                } else if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_DIVIDE))) {
                    if ((dr.digit01.value > 9) || (mdr.digit.value > 9)) {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                    if (TestTrigger(TC_1_TRIGGER)) {
                        temp = dr.digit01.value;
                    } else {
                        temp = 9 - dr.digit01.value;
                    }
                    SetMAR(MAR_MAR, 300 + 10 * mdr.digit.value + (temp + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                    if (!ReadMemory(MAR_MAR)) break;
                    if (mdr.digit.flag || ((temp == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                        SetTrigger(CARRY_OUT_TRIGGER, ON);
                    }
                    SetTrigger(CARRY_IN_TRIGGER, OFF);
                    ClearDR();
                }

                // Set next cycle
                cycle = 14;
                break;

            case 14:    // E-14

                // Process operation
                if ((opCode == A_OPCODE) || (opCode == AM_OPCODE) || (opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {

                    if ((opCode != C_OPCODE) && (opCode != CM_OPCODE)) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (!TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (!((opCode == C_OPCODE) || (opCode == CM_OPCODE))) {
                            if (!WriteMemory(OR2_MAR)) break;
                        }
                    }

                    IncrementMAR(OR2_MAR, -1);
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    if (TestTrigger(CARRY_OUT_TRIGGER)) {
                        SetTrigger(CARRY_IN_TRIGGER, ON);
                    }
                    if (TestTrigger(FIELD_MK_2_TRIGGER) && TestTrigger(EZ_TRIGGER)) {
                        SetTrigger(HP_TRIGGER, OFF);
                    }

                } else if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_DIVIDE))) {
                    if (TestTrigger(CARRY_OUT_TRIGGER)) {
                        SetTrigger(CARRY_IN_TRIGGER, ON);
                    }
                    if (mdr.digit.flag) {
                        SetMDRFlag(FALSE);
                    }
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)  && TestTrigger(DIV_ADD_TRIGGER) && TestTrigger(DIV_LAST_CYC_TRIGGER) &&
                        TestTrigger(DIV_SIGN_TRIGGER)) {
                        SetMDRFlag(TRUE);
                    }
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    if (TestTrigger(DIV_ADD_TRIGGER) && TestTrigger(DIV_LAST_CYC_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER)) {
                        SetMDRFlag(TRUE);
                    }
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);
                    if ((opCode == FDIV_OPCODE) && TestTrigger(DIV_ADD_TRIGGER) && TestTrigger(DIV_LAST_CYC_TRIGGER) &&
                        TestTrigger(FIELD_MK_2_TRIGGER)) {
                        ClearSingleMAR(PR1_MAR);
                        LoadMAR(OR2_MAR);
                        SaveMAR(PR1_MAR);
                    }
                    if (TestTrigger(FIELD_MK_2_TRIGGER) && !TestTrigger(DIV_ADD_TRIGGER) && TestTrigger(CARRY_OUT_TRIGGER)) {
                        SetMQR(mqr.value + 1);
                    }

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) {
                    if (fpMode == FP_EXP_COMPARE) {
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        if (TestTrigger(CARRY_OUT_TRIGGER)) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                        }
                        if (!TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 11;
                        } else {
                            if (TestTrigger(TC_1_TRIGGER) && TestTrigger(CARRY_OUT_TRIGGER)) {
                                SetTrigger(D_GT_99_TRIGGER, ON);
                                SetTrigger(EZ_TRIGGER, OFF);
                            }
                            if (!TestTrigger(TC_1_TRIGGER) && !TestTrigger(CARRY_OUT_TRIGGER)) {
                                SetTrigger(CNTR_COMP_TRIGGER, ON);
                            }
                            if (TestTrigger(EZ_TRIGGER) && !TestTrigger(D_GT_99_TRIGGER)) {
                                fpMode = FP_FRACTION_ADD;
                                SetTrigger(TC_1_TRIGGER, (opCode == FADD_OPCODE) ? ON : OFF);
                                SetTrigger(HP_TRIGGER, ON);
                                SetTrigger(EZ_TRIGGER, ON);
                                SetTrigger(CARRY_IN_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 11;
                            } else if (TestTrigger(HP_TRIGGER)) {
                                fpMode = FP_SCAN_Q;
                                SetTrigger(SCAN_Q_TRIGGER, ON);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 24;
                            } else {
                                fpMode = FP_EXP_TRANSMIT;
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 24;
                            }
                        }
                        break;

                    } else if (fpMode == FP_FRACTION_ADD) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (!TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (!WriteMemory(OR2_MAR)) break;
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        if (TestTrigger(CARRY_OUT_TRIGGER)) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                        }
                        if (TestTrigger(FIELD_MK_2_TRIGGER) && TestTrigger(EZ_TRIGGER)) {
                            SetTrigger(HP_TRIGGER, OFF);
                        }
                        if (!TestTrigger(REC_CTRL_TRIGGER) && !TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 11;
                        } else if (!TestTrigger(REC_CTRL_TRIGGER) && TestTrigger(FIELD_MK_1_TRIGGER) &&
                                   !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 21;
                        } else if (!TestTrigger(RE_COMP_TRIGGER) && TestTrigger(REC_CTRL_TRIGGER)) {
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            cycle = 21;
                        } else if (TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 23;
                        } else {
                            SetTrigger(HI_ORDER_ZERO_TRIGGER, (mdr.digit.value == 0) ? ON : OFF);
                            if (TestTrigger(TC_1_TRIGGER) && TestTrigger(CARRY_OUT_TRIGGER)) {
                                SetTrigger(NORM_SHIFT_R_TRIGGER, ON);
                                SetTrigger(CARRY_IN_TRIGGER, OFF);
                                fpMode = FP_EXP_MODIFY_ENTRY;
                                cycle = 24;
                            } else if (TestTrigger(EZ_TRIGGER)) {
                                SetTrigger(UNFLO_ZERO_TRIGGER, ON);
                                fpMode = FP_DIGIT_FORCE;
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                SetTrigger(L1_MODULO_TRIGGER, OFF);
                                SetTrigger(L2_MODULO_TRIGGER, OFF);
                                cycle = 24;
                            } else if (!TestTrigger(TC_1_TRIGGER) && TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
                                SaveMAR(PR2_MAR);
                                SaveMAR(PR3_MAR);
                                SetTrigger(INCR_TRIGGER, ON);
                                SetTrigger(DECR_TRIGGER, OFF);
                                fpMode = FP_SCAN_ZERO;
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 24;
                            } else {
                                cycle = 1;
                            }
                        }
                        break;

                    } else if (fpMode == FP_EXP_MODIFY) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (!TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (!WriteMemory(OR2_MAR)) break;
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        if (TestTrigger(CARRY_OUT_TRIGGER)) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                        }
                        if (!TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 21;
                        } else if (!TestTrigger(RE_COMP_TRIGGER) && TestTrigger(REC_CTRL_TRIGGER)) {
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            cycle = 21;
                        } else {
                            if (TestTrigger(TC_1_TRIGGER) && TestTrigger(CARRY_OUT_TRIGGER)) {
                                SetTrigger(OFLO_UNFLO_TRIGGER, ON);
                                if (!TestTrigger(HP_TRIGGER)) {
                                    SetTrigger(UNFLO_ZERO_TRIGGER, ON);
                                }
                            }
                            if (((opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) &&
                                TestTrigger(OFLO_CORR_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER)) {
                                SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
                                SetTrigger(UNFLO_ZERO_TRIGGER, OFF);
                                SetTrigger(OFLO_CORR_TRIGGER, OFF);
                            }
                            fpMode = FP_EXP_MODIFY_EXIT;
                            cycle = 24;
                        }
                        break;

                    } else if (fpMode == FP_EXP_ADD) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && TestTrigger(HP_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 1;
                        }
                        if (!TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            mdr.digit.flag = 0;
                        }
                        if (!WriteMemory(OR2_MAR)) break;
                        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SetTrigger(HI_ORDER_ZERO_TRIGGER,
                                       ((mdr.digit.value == 0) &&
                                        (((opCode == FMUL_OPCODE) && TestTrigger(HP_TRIGGER)) ||
                                         ((opCode == FDIV_OPCODE) && !TestTrigger(HP_TRIGGER))))
                                       ? ON : OFF);
                            SetTrigger(D_GT_99_TRIGGER, TestTrigger(HP_TRIGGER) ? ON : OFF);
                        }
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        if (TestTrigger(CARRY_OUT_TRIGGER)) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                        }
                        if (TestTrigger(FIELD_MK_2_TRIGGER) && TestTrigger(EZ_TRIGGER)) {
                            SetTrigger(HP_TRIGGER, OFF);
                        }
                        if (!TestTrigger(REC_CTRL_TRIGGER) && !TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 11;
                        } else if (!TestTrigger(REC_CTRL_TRIGGER) && TestTrigger(FIELD_MK_1_TRIGGER) &&
                                   !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 21;
                        } else if (!TestTrigger(RE_COMP_TRIGGER) && TestTrigger(REC_CTRL_TRIGGER)) {
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            cycle = 21;
                        } else if (TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 23;
                        } else {
                            ClearSingleMAR(OR3_MAR);
                            LoadMAR(OR2_MAR);
                            SaveMAR(OR3_MAR);
                            SaveMAR(PR3_MAR);
                            SaveMAR(PR2_MAR);
                            IncrementMAR(PR2_MAR, -1);
                            if (TestTrigger(TC_1_TRIGGER) && TestTrigger(CARRY_OUT_TRIGGER)) {
                                SetTrigger(OFLO_UNFLO_TRIGGER, ON);
                                if (!TestTrigger(D_GT_99_TRIGGER)) {
                                    SetTrigger(UNFLO_ZERO_TRIGGER, ON);
                                }
                                if ((mdr.digit.value == 0) && TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
                                    SetTrigger(OFLO_CORR_TRIGGER, ON);
                                }
                            }
                            if (opCode == FMUL_OPCODE) {
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                fpMode = FP_MULTIPLY;
                                cycle = 32;
                            } else {
                                fpMode = FP_FRACTION_COMPARE;
                                SetTrigger(HP_TRIGGER, ON);
                                SetTrigger(EZ_TRIGGER, ON);
                                SetTrigger(CARRY_IN_TRIGGER, OFF);
                                SetTrigger(TC_1_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 11;
                            }
                        }
                        break;

                    } else if (fpMode == FP_FRACTION_COMPARE) {
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        if (TestTrigger(CARRY_OUT_TRIGGER)) {
                            SetTrigger(CARRY_IN_TRIGGER, ON);
                        }
                        if (!TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                            cycle = 11;
                        } else {
                            SetTrigger(EXP_MODIFY_REQD_TRIGGER, TestTrigger(HP_TRIGGER) ? ON : OFF);
                            fpMode = FP_FALSE_TRANSMIT;
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            cycle = 24;
                        }
                        break;
                    }
                }

                // Set next cycle
                if ((opCode == A_OPCODE) || (opCode == AM_OPCODE) || (opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                    if (!TestTrigger(REC_CTRL_TRIGGER) && !TestTrigger(FIELD_MK_1_TRIGGER) &&
                        !TestTrigger(FIELD_MK_2_TRIGGER)) {
                        cycle = 11;
                    } else if (!TestTrigger(REC_CTRL_TRIGGER) && TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                        cycle = 21;
                    } else if (!TestTrigger(RE_COMP_TRIGGER) && TestTrigger(REC_CTRL_TRIGGER)) {
                        SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                        cycle = 21;
                    } else if (TestTrigger(RE_COMP_TRIGGER) && !TestTrigger(FIELD_MK_2_TRIGGER)) {
                        cycle = 23;
                    } else {
                        cycle = 1;
                    }

                } else if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_DIVIDE))) {
                    if (!TestTrigger(FIELD_MK_1_TRIGGER)) {
                        cycle = 11;
                    } else if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                        if (TestTrigger(DIV_ADD_TRIGGER)) {
                            cycle = 42;
                        } else {
                            cycle = 44;
                        }
                    } else {
                        cycle = 21;
                    }
                }
                break;

            case 15:    // E-15  <=  BT, BTFL, BTM

                // Save return address
                LoadMAR(IR1_MAR);
                SaveMAR(IR2_MAR);

                // Set auxiliary triggers
                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                SetTrigger(BT_BTM_BTFL_TRIGGER, ON);

                // Set next cycle
                cycle = 16;
                break;

            case 16:    // E-16

                // Branch to address
                LoadMAR(OR2_MAR);
                SaveMAR(IR1_MAR);

                // Update transmit address
                IncrementMAR(OR2_MAR, -1);

                // Set next cycle
                cycle = 26;
                break;

            case 17:    // E-17

                (void)printf("Unused cycle: E-17\n");
                runState = CHECK_STOP_STATE;
                break;

            case 18:    // E-18  <=  B, BB, BI, BNI

                // Branch to address
                if ((opCode == B_OPCODE)   || (opCode == BI_OPCODE)  || (opCode == BNI_OPCODE) || (opCode == BD_OPCODE)  ||
                    (opCode == BNF_OPCODE) || (opCode == BNR_OPCODE) || (opCode == BNG_OPCODE)) {
                    LoadMAR(OR2_MAR);

                } else if (opCode == BB_OPCODE) {
                    if (TestTrigger(SAVE_CTRL_TRIGGER)) {
                        SetTrigger(SAVE_CTRL_TRIGGER, OFF);
                        LoadMAR(PR1_MAR);
                    } else if (TestTrigger(BT_BTM_BTFL_TRIGGER)) {
                        SetTrigger(SAVE_2_TRIGGER, ON);
                        SetTrigger(BT_BTM_BTFL_TRIGGER, OFF);
                        LoadMAR(IR2_MAR);
                    } else {
                        SetTrigger(MAR_CHK_TRIGGER, ON);
                        break;
                    }
                }
                SaveMAR(IR1_MAR);

                // Set next cycle
                cycle = 19;
                break;

            case 19:    // E-19

                // Set next cycle
                if ((opCode == M_OPCODE) || (opCode == MM_OPCODE) || (opCode == FMUL_OPCODE)) {
                    if (!TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(CARRY_OUT_TRIGGER)) {
                        cycle = 33;
                    } else if (TestTrigger(CARRY_OUT_TRIGGER)) {
                        cycle = 39;
                    } else if (opCode == FMUL_OPCODE) {
                        if (TestTrigger(EZ_TRIGGER)) {
                            SetTrigger(UNFLO_ZERO_TRIGGER, ON);
                            SetTrigger(HP_TRIGGER, OFF);
                            SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
                            SetTrigger(EXP_MODIFY_REQD_TRIGGER, OFF);
                        }

                        fpMode = FP_EXP_MODIFY_ENTRY;
                        cycle = 24;
                    } else {
                        cycle = 1;
                    }

                } else {
                    cycle = 1;
                }
                break;

            case 20:    // E-20

                (void)printf("Unused cycle: E-20\n");
                runState = CHECK_STOP_STATE;
                break;

            case 21:    // E-21

                // Process operation
                if ((opCode == A_OPCODE) || (opCode == AM_OPCODE) || (opCode == S_OPCODE) || (opCode == SM_OPCODE) ||
                    (opCode == C_OPCODE) || (opCode == CM_OPCODE)) {
                    ClearDR();
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    if (TestTrigger(REC_CTRL_TRIGGER)) {
                        LoadMAR(OR3_MAR);
                        SaveMAR(OR2_MAR);
                        SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                        SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                        SetTrigger(RE_COMP_TRIGGER, ON);
                    }

                } else if ((opCode == D_OPCODE) || (opCode == DM_OPCODE) || ((opCode == FDIV_OPCODE) && (fpMode == FP_DIVIDE))) {
                    SetTrigger(CARRY_OUT_TRIGGER, OFF);
                    SetTrigger(FIELD_MK_2_TRIGGER, ON);
                    ClearDR();

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE)) {
                    if (fpMode == FP_FRACTION_ADD) {
                        ClearDR();
                        SetTrigger(CARRY_OUT_TRIGGER, OFF);
                        if (TestTrigger(REC_CTRL_TRIGGER)) {
                            LoadMAR(OR3_MAR);
                            SaveMAR(OR2_MAR);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            SetTrigger(RE_COMP_TRIGGER, ON);
                        }

                    } else if (fpMode == FP_EXP_MODIFY) {
                        SetTrigger(CARRY_OUT_TRIGGER, OFF);
                        if (TestTrigger(REC_CTRL_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                            IncrementMAR(OR2_MAR, 2);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            SetTrigger(RE_COMP_TRIGGER, ON);
                        } else if (TestTrigger(RE_COMP_TRIGGER)) {
                        } else if (TestTrigger(NORM_SHIFT_R_TRIGGER)) {
                            SetDR(0, TestTrigger(FIRST_CYCLE_TRIGGER) ? 1 : 0);
                            if (!TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                        } else {
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(TC_1_TRIGGER, OFF);
                            }
                            SetDR(0, TestTrigger(FIRST_CYCLE_TRIGGER) ? mars[CR1_MAR].digit00001.value
                                                                       : mars[CR1_MAR].digit00010.value);
                            if (!TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                        }
                    }

                } else if ((opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) {
                    if (fpMode == FP_EXP_ADD) {
                        ClearDR();
                        SetTrigger(CARRY_OUT_TRIGGER, OFF);
                        if (TestTrigger(REC_CTRL_TRIGGER)) {
                            LoadMAR(OR3_MAR);
                            SaveMAR(OR2_MAR);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            SetTrigger(RE_COMP_TRIGGER, ON);
                        }

                    } else if (fpMode == FP_EXP_MODIFY) {
                        SetTrigger(CARRY_OUT_TRIGGER, OFF);
                        if (TestTrigger(REC_CTRL_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                            IncrementMAR(OR2_MAR, 2);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            SetTrigger(RE_COMP_TRIGGER, ON);
                        } else if (TestTrigger(RE_COMP_TRIGGER)) {
                        } else {
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                int boundary = TestTrigger(OFLO_CORR_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER);
                                SetTrigger(TC_1_TRIGGER,
                                           ((opCode == FMUL_OPCODE) || ((opCode == FDIV_OPCODE) && boundary)) ? OFF : ON);
                                if ((opCode == FDIV_OPCODE) && boundary) {
                                    SetTrigger(HP_TRIGGER, OFF);
                                }
                            }
                            SetDR(0, (TestTrigger(FIRST_CYCLE_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER)) ? 1 : 0);
                            if (!TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                        }
                    }
                }

                // Set next cycle
                cycle = 12;
                break;

            case 22:    // E-22

                (void)printf("Unused cycle: E-22\n");
                runState = CHECK_STOP_STATE;
                break;

            case 23:    // E-23

                // Process operation
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                SetTrigger(CARRY_OUT_TRIGGER, OFF);

                // Set next cycle
                cycle = 12;
                break;

            case 24:    // E-24  <=  FSL, FSR

                // Process operation
                if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE) ||
                    (opCode == FSL_OPCODE)  || (opCode == FSR_OPCODE)) {
                    switch (fpMode) {

                        case FP_SCAN_Q:
                            SetTrigger(DECR_TRIGGER, ON);
                            SetTrigger(INCR_TRIGGER, OFF);
                            if (!ReadMemory(OR1_MAR)) break;
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                if (mdr.digit.flag) {
                                    SetTrigger(SCAN_MINUS_TRIGGER, ON);
                                }
                            } else {
                                if (mdr.digit.flag) {
                                    SetTrigger(SCAN_Q_EXIT_TRIGGER, ON);
                                }
                            }
                            IncrementMAR(OR1_MAR, -1);
                            break;

                        case FP_EXP_TRANSMIT:
                            if (!ReadMemory(OR4_MAR)) break;
                            IncrementMAR(OR4_MAR, -1);
                            break;

                        case FP_SCAN_P:
                            if (!ReadMemory(PR2_MAR)) break;
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                if (mdr.digit.flag) {
                                    SetTrigger(SCAN_MINUS_TRIGGER, ON);
                                }
                            } else {
                                if (mdr.digit.flag) {
                                    SetTrigger(FIELD_MK_1_TRIGGER, ON);
                                }
                            }
                            IncrementMAR(PR2_MAR, -1);
                            break;

                        case FP_SHIFT_RIGHT:
                            if (!ReadMemory(PR2_MAR)) break;
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                            IncrementMAR(PR2_MAR, -1);
                            break;

                        case FP_ZERO_FILL_R:
                            if (!ReadMemory(PR3_MAR)) break;
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_2_TRIGGER, ON);
                            }
                            SaveMAR(PR3_MAR);
                            break;

                        case FP_FSR_TRANSMIT:
                            if (!ReadMemory(OR2_MAR)) break;
                            SetTrigger(SCAN_MINUS_TRIGGER, mdr.digit.flag ? ON : OFF);
                            break;

                        case FP_EXP_MODIFY_ENTRY:
                            LoadMAR(OR5_MAR);
                            SaveMAR(OR2_MAR);
                            SaveMAR(OR3_MAR);
                            SaveMAR(OR5_MAR);
                            SetTrigger(HP_AUX_TRIGGER, TestTrigger(HP_TRIGGER));
                            SetTrigger(RE_COMP_TRIGGER, OFF);
                            SetTrigger(REC_CTRL_TRIGGER, OFF);
                            break;

                        case FP_EXP_MODIFY_EXIT:
                            LoadMAR(OR2_MAR);
                            SaveMAR(OR2_MAR);
                            SaveMAR(PR3_MAR);
                            SetTrigger(HP_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            break;

                        case FP_SHIFT_R1FILL:
                            if (!ReadMemory(PR2_MAR)) break;
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                            if (TestTrigger(FORCE_FLAG_1_TRIGGER)) {
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            }
                            IncrementMAR(PR2_MAR, -1);
                            break;

                        case FP_DIGIT_FORCE:
                            if (!ReadMemory(OR5_MAR)) break;
                            SetTrigger(DECR_TRIGGER, ON);
                            SetTrigger(INCR_TRIGGER, OFF);
                            if (TestTrigger(L1_MODULO_TRIGGER) && TestTrigger(L2_MODULO_TRIGGER) &&
                                !TestTrigger(FIRST_CYCLE_TRIGGER) && mdr.digit.flag) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                            break;

                        case FP_SCAN_ZERO:
                            if (!ReadMemory(PR2_MAR)) break;
                            if (!TestTrigger(HP_TRIGGER)) {
                                SetTrigger(SCAN_MINUS_TRIGGER, ON);
                            }
                            if (mdr.digit.value != 0) {
                                SetTrigger(SIG_DIGIT_TRIGGER, ON);
                            }
                            IncrementMAR(PR2_MAR, 1);
                            break;

                        case FP_SHIFT_LEFT:
                            if (!ReadMemory(PR2_MAR)) break;
                            SetTrigger(DECR_TRIGGER, OFF);
                            SetTrigger(INCR_TRIGGER, ON);
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                            IncrementMAR(PR2_MAR, 1);
                            break;

                        case FP_ZERO_FILL_L:
                            if (!ReadMemory(PR3_MAR)) break;
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_2_TRIGGER, ON);
                            }
                            SaveMAR(PR3_MAR);
                            break;

                        case FP_FALSE_TRANSMIT:
                            if (!ReadMemory(OR3_MAR)) break;
                            if (!TestTrigger(FIRST_CYCLE_TRIGGER) && mdr.digit.flag) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                            IncrementMAR(OR3_MAR, -1);
                            break;

                        case FP_LOAD_DIVIDEND_ENTRY:
                            LoadMAR(PR2_MAR);
                            ClearSingleMAR(OR1_MAR);
                            ClearSingleMAR(OR2_MAR);
                            ClearSingleMAR(OR3_MAR);
                            ClearSingleMAR(PR1_MAR);
                            SaveMAR(PR2_MAR);
                            SaveMAR(OR2_MAR);
                            if (!TestTrigger(EXP_MODIFY_REQD_TRIGGER)) {
                                IncrementMAR(OR2_MAR, -1);
                            }
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            break;

                        case FP_DIVIDE_ENTRY:
                            SetTrigger(EZ_TRIGGER, ON);
                            LoadMAR(PR2_MAR);
                            ClearSingleMAR(OR1_MAR);
                            ClearSingleMAR(OR2_MAR);
                            ClearSingleMAR(OR3_MAR);
                            ClearSingleMAR(PR1_MAR);
                            SaveMAR(PR2_MAR);
                            SaveMAR(OR2_MAR);
                            SaveMAR(OR3_MAR);
                            break;

                        case FP_FSR_ZERO_FILL:
                            SetMDR(0);
                            if (!WriteMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, -1);
                            break;

                        case FP_FSL_SCAN:
                            if (!ReadMemory(OR1_MAR)) break;
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                if (mdr.digit.flag) {
                                    SetTrigger(SCAN_MINUS_TRIGGER, ON);
                                }
                            } else {
                                if (mdr.digit.flag) {
                                    SetTrigger(FIELD_MK_1_TRIGGER, ON);
                                }
                            }
                            if (!TestTrigger(FIELD_MK_1_TRIGGER)) {
                                IncrementMAR(OR1_MAR, -1);
                            }
                            break;

                        case FP_FSL_ZERO_FILL:
                            if (!ReadMemory(OR2_MAR)) break;
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_2_TRIGGER, ON);
                            }
                            SaveMAR(OR2_MAR);
                            break;

                        default:
                            (void)printf("Bad fpMode at E-24: %d\n", fpMode);
                            runState = CHECK_STOP_STATE;
                    }
                    cycle = 25;

                } else {
                    // Unused cycle
                    (void)printf("Unused cycle: E-24\n");
                    runState = CHECK_STOP_STATE;
                }
                break;

            case 25:    // E-25

                // Process operation
                if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE) || (opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE) ||
                    (opCode == FSL_OPCODE)  || (opCode == FSR_OPCODE)) {
                    switch (fpMode) {

                        case FP_SCAN_Q: {
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            if (TestTrigger(SCAN_Q_EXIT_TRIGGER)) {
                                if (!ReadMemory(OR2_MAR)) break;
                                if (mdr.digit.flag) {
                                    SetTrigger(HP_TRIGGER, OFF);
                                }
                                cycle = 1;
                                break;
                            }
                            int nextCR1 = mars[CR1_MAR].value + (TestTrigger(CNTR_COMP_TRIGGER) ? 1 : -1);
                            IncrementMAR(CR1_MAR, TestTrigger(CNTR_COMP_TRIGGER) ? 1 : -1);
                            if (!TestTrigger(D_GT_99_TRIGGER) && ((nextCR1 % 100) == 0)) {
                                fpMode = FP_FRACTION_ADD;
                                SetTrigger(TC_1_TRIGGER, (opCode == FADD_OPCODE) ? ON : OFF);
                                SetTrigger(HP_TRIGGER, ON);
                                SetTrigger(EZ_TRIGGER, ON);
                                SetTrigger(CARRY_IN_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 11;
                            } else {
                                cycle = 24;
                            }
                            break;
                        }

                        case FP_EXP_TRANSMIT:
                            if (!WriteMemory(OR5_MAR)) break;
                            IncrementMAR(OR5_MAR, -1);
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                                cycle = 24;
                            } else {
                                fpMode = FP_SCAN_P;
                                LoadMAR(OR2_MAR);
                                SaveMAR(PR2_MAR);
                                LoadMAR(OR2_MAR);
                                SaveMAR(PR3_MAR);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                IncrementMAR(OR5_MAR, 2);
                                cycle = 24;
                            }
                            break;

                        case FP_SCAN_P: {
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                fpMode = FP_RESULT_TRANSMIT;
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                cycle = 26;
                                break;
                            }
                            int nextCR1 = mars[CR1_MAR].value + (TestTrigger(CNTR_COMP_TRIGGER) ? 1 : -1);
                            IncrementMAR(CR1_MAR, TestTrigger(CNTR_COMP_TRIGGER) ? 1 : -1);
                            if (!TestTrigger(D_GT_99_TRIGGER) && ((nextCR1 % 100) == 0)) {
                                fpMode = FP_SHIFT_RIGHT;
                                SetTrigger(DECR_TRIGGER, ON);
                                SetTrigger(INCR_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 24;
                            } else {
                                cycle = 24;
                            }
                            break;
                        }

                        case FP_SHIFT_RIGHT:
                            SetMDRFlag(TestTrigger(FIRST_CYCLE_TRIGGER) && TestTrigger(SCAN_MINUS_TRIGGER));
                            if (!WriteMemory(PR3_MAR)) break;
                            IncrementMAR(PR3_MAR, -1);
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                fpMode = FP_ZERO_FILL_R;
                            }
                            cycle = 24;
                            break;

                        case FP_ZERO_FILL_R: {
                            bool done = TestTrigger(FIELD_MK_2_TRIGGER);
                            if (!done) {
                                if (!ReadMemory(PR3_MAR)) break;
                            }
                            SetMDR(done ? 0x10 : 0);
                            if (!WriteMemory(PR3_MAR)) break;
                            IncrementMAR(PR3_MAR, -1);
                            if (done) {
                                fpMode = FP_FRACTION_ADD;
                                SetTrigger(TC_1_TRIGGER, (opCode == FADD_OPCODE) ? ON : OFF);
                                SetTrigger(HP_TRIGGER, ON);
                                SetTrigger(EZ_TRIGGER, ON);
                                SetTrigger(CARRY_IN_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                cycle = 11;
                            } else {
                                cycle = 24;
                            }
                            break;
                        }

                        case FP_EXP_MODIFY_ENTRY:
                            SetTrigger(HP_TRIGGER, ON);
                            SetTrigger(EZ_TRIGGER, ON);
                            SetTrigger(CARRY_IN_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                            fpMode = FP_EXP_MODIFY;
                            cycle = 21;
                            break;

                        case FP_EXP_MODIFY_EXIT:
                            LoadMAR(OR2_MAR);
                            SaveMAR(PR2_MAR);
                            IncrementMAR(PR2_MAR, -1);
                            SetTrigger(HP_TRIGGER, TestTrigger(HP_AUX_TRIGGER));
                            if (opCode == FMUL_OPCODE) {
                                LoadMAR(PR1_MAR);
                                SaveMAR(OR1_MAR);
                                if (TestTrigger(EXP_MODIFY_REQD_TRIGGER)) {
                                    IncrementMAR(OR1_MAR, 1);
                                }
                            } else if (opCode == FDIV_OPCODE) {
                                LoadMAR(PR1_MAR);
                                SaveMAR(OR1_MAR);
                            }
                            if (TestTrigger(NORM_SHIFT_R_TRIGGER)) {
                                if (TestTrigger(OFLO_UNFLO_TRIGGER) || TestTrigger(UNFLO_ZERO_TRIGGER)) {
                                    fpMode = FP_DIGIT_FORCE;
                                    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                    SetTrigger(L1_MODULO_TRIGGER, OFF);
                                    SetTrigger(L2_MODULO_TRIGGER, OFF);
                                } else {
                                    fpMode = FP_SHIFT_R1FILL;
                                    SetTrigger(DECR_TRIGGER, ON);
                                    SetTrigger(INCR_TRIGGER, OFF);
                                    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                    SetTrigger(FORCE_FLAG_1_TRIGGER, OFF);
                                }
                                cycle = 24;
                            } else {
                                if (TestTrigger(OFLO_UNFLO_TRIGGER) || TestTrigger(UNFLO_ZERO_TRIGGER)) {
                                    fpMode = FP_DIGIT_FORCE;
                                    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                    SetTrigger(L1_MODULO_TRIGGER, OFF);
                                    SetTrigger(L2_MODULO_TRIGGER, OFF);
                                    cycle = 24;
                                } else if ((opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) {
                                    fpMode = FP_PRODUCT_TRANSMIT;
                                    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                                    cycle = 26;
                                } else {
                                    cycle = 1;
                                }
                            }
                            break;

                        case FP_SHIFT_R1FILL:
                            SetMDRFlag(TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(HP_TRIGGER));
                            if (!WriteMemory(PR3_MAR)) break;
                            IncrementMAR(PR3_MAR, -1);
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            if (TestTrigger(FORCE_FLAG_1_TRIGGER)) {
                                cycle = 1;
                            } else if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                SetMDR(0x11);
                                if (!WriteMemory(PR3_MAR)) break;
                                IncrementMAR(PR3_MAR, -1);
                                SetTrigger(FORCE_FLAG_1_TRIGGER, ON);
                                cycle = 1;
                            } else {
                                cycle = 24;
                            }
                            break;

                        case FP_DIGIT_FORCE: {
                            bool infinity = !TestTrigger(UNFLO_ZERO_TRIGGER);
                            if (!TestTrigger(L1_MODULO_TRIGGER)) {
                                SetMDR(infinity ? 9 : (0x10 | 9));
                                if (!WriteMemory(OR5_MAR)) break;
                                IncrementMAR(OR5_MAR, -1);
                                if (!infinity) {
                                    SetTrigger(EZ_TRIGGER, ON);
                                }
                                SetTrigger(L1_MODULO_TRIGGER, ON);
                                cycle = 24;

                            } else if (!TestTrigger(L2_MODULO_TRIGGER)) {
                                SetMDR(0x10 | 9);
                                if (!WriteMemory(OR5_MAR)) break;
                                IncrementMAR(OR5_MAR, -1);
                                SetTrigger(L2_MODULO_TRIGGER, ON);
                                cycle = 24;

                            } else if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                SetMDR(infinity ? ((TestTrigger(HP_TRIGGER) ? 0 : 0x10) | 9) : 0);
                                if (!WriteMemory(OR5_MAR)) break;
                                IncrementMAR(OR5_MAR, -1);
                                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                                cycle = 24;

                            } else if (!TestTrigger(FIELD_MK_1_TRIGGER)) {
                                SetMDR(infinity ? 9 : 0);
                                if (!WriteMemory(OR5_MAR)) break;
                                IncrementMAR(OR5_MAR, -1);
                                cycle = 24;

                            } else {
                                SetMDR((infinity ? 9 : 0) | 0x10);
                                if (!WriteMemory(OR5_MAR)) break;
                                if (TestTrigger(OFLO_UNFLO_TRIGGER)) {
                                    SetTrigger(EXP_CHK_TRIGGER, ON);
                                }
                                cycle = 1;
                            }
                            break;
                        }

                        case FP_SCAN_ZERO:
                            SetTrigger(CNTR_COMP_TRIGGER, OFF);
                            if (!TestTrigger(SIG_DIGIT_TRIGGER)) {
                                IncrementMAR(CR1_MAR, 1);
                            }
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            if (TestTrigger(SIG_DIGIT_TRIGGER)) {
                                IncrementMAR(PR2_MAR, -1);
                                fpMode = FP_SHIFT_LEFT;
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                            }
                            cycle = 24;
                            break;

                        case FP_SHIFT_LEFT:
                            if (TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(SCAN_MINUS_TRIGGER)) {
                                fpMode = FP_ZERO_FILL_L;
                            } else {
                                if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                    SetMDRFlag(TRUE);
                                } else if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                    SetMDRFlag(FALSE);
                                }
                                if (!WriteMemory(PR3_MAR)) break;
                                IncrementMAR(PR3_MAR, 1);
                                if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                    fpMode = FP_ZERO_FILL_L;
                                }
                            }
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            cycle = 24;
                            break;

                        case FP_ZERO_FILL_L: {
                            bool negative = TestTrigger(SCAN_MINUS_TRIGGER);
                            if (negative) {
                                SetMDR(TestTrigger(FIELD_MK_2_TRIGGER) ? 0x10 : 0);
                                if (!WriteMemory(PR3_MAR)) break;
                                IncrementMAR(PR3_MAR, 1);
                            } else {
                                if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                                    if (!WriteMemory(PR3_MAR)) break;
                                } else {
                                    SetMDR(0);
                                    if (!WriteMemory(PR3_MAR)) break;
                                }
                                IncrementMAR(PR3_MAR, 1);
                            }
                            if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                                fpMode = FP_EXP_MODIFY_ENTRY;
                            }
                            cycle = 24;
                            break;
                        }

                        case FP_FALSE_TRANSMIT:
                            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                                ClearSingleMAR(PR2_MAR);
                                SetMAR(MAR_MAR, 100);
                                SaveMAR(PR2_MAR);
                                IncrementMAR(PR2_MAR, -1);
                                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            } else {
                                LoadMAR(PR2_MAR);
                                SaveMAR(PR2_MAR);
                                IncrementMAR(PR2_MAR, -1);
                            }
                            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                fpMode = FP_LOAD_DIVIDEND_ENTRY;
                            }
                            cycle = 24;
                            break;

                        case FP_LOAD_DIVIDEND_ENTRY:
                            LoadMAR(PR3_MAR);
                            SaveMAR(OR1_MAR);
                            fpMode = FP_LOAD_DIVIDEND;
                            cycle = 32;
                            break;

                        case FP_DIVIDE_ENTRY:
                            LoadMAR(OR4_MAR);
                            SaveMAR(OR1_MAR);
                            SaveMAR(PR1_MAR);
                            SetTrigger(HP_TRIGGER, !TestTrigger(DIV_SIGN_TRIGGER));
                            fpMode = FP_DIVIDE;
                            cycle = 11;
                            break;

                        case FP_FSR_ZERO_FILL:
                            if (mars[OR2_MAR].value == mars[OR1_MAR].value) {
                                cycle = 1;
                            } else {
                                cycle = 24;
                            }
                            break;

                        case FP_FSL_SCAN:
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                SetMDRFlag(FALSE);
                                if (!WriteMemory(OR1_MAR)) break;
                                fpMode = FP_FSL_TRANSMIT;
                                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                                SetTrigger(DECR_TRIGGER, OFF);
                                SetTrigger(INCR_TRIGGER, ON);
                                cycle = 26;
                            } else {
                                cycle = 24;
                            }
                            break;

                        case FP_FSL_ZERO_FILL: {
                            bool negative = TestTrigger(SCAN_MINUS_TRIGGER);
                            bool found = TestTrigger(FIELD_MK_2_TRIGGER);
                            if (negative) {
                                SetMDR(found ? 0x10 : 0);
                                if (!WriteMemory(OR2_MAR)) break;
                                IncrementMAR(OR2_MAR, 1);
                            } else {
                                if (!found) {
                                    SetMDR(0);
                                }
                                if (!WriteMemory(OR2_MAR)) break;
                                IncrementMAR(OR2_MAR, 1);
                            }
                            cycle = found ? 1 : 24;
                            break;
                        }

                        case FP_FSR_TRANSMIT:
                            cycle = 26;
                            break;

                        default:
                            (void)printf("Bad fpMode at E-25: %d\n", fpMode);
                            runState = CHECK_STOP_STATE;
                    }

                } else {
                    // Unused cycle
                    (void)printf("Unused cycle: E-25\n");
                    runState = CHECK_STOP_STATE;
                }
                break;

            case 26:    // E-26  <=  TD, TDM, TF, TFL, TFM, TNF, TNS, TR

                // Process operation
                if ((opCode == TF_OPCODE) || (opCode == TFM_OPCODE) || (opCode == BT_OPCODE) || (opCode == BTM_OPCODE)) {
                    if (!ReadMemory(OR1_MAR)) break;
                    IncrementMAR(OR1_MAR, -1);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }

                } else if ((opCode == TFL_OPCODE) || (opCode == BTFL_OPCODE)) {
                    if (!ReadMemory(OR1_MAR)) break;
                    IncrementMAR(OR1_MAR, -1);
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        if (!TestTrigger(L1_MODULO_TRIGGER) && !TestTrigger(L2_MODULO_TRIGGER)) {
                            SetTrigger(L1_MODULO_TRIGGER, ON);
                            SetTrigger(L2_MODULO_TRIGGER, ON);
                        } else if (TestTrigger(L1_MODULO_TRIGGER)) {
                            SetTrigger(L1_MODULO_TRIGGER, OFF);
                        } else {
                            SetTrigger(L2_MODULO_TRIGGER, OFF);
                        }
                    }
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }

                } else if (opCode == TR_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    IncrementMAR(OR1_MAR, 1);
                    if ((mdr.digit.value == RECORD_MARK) || (mdr.digit.value == RECORD_GROUP_MARK)) {
                        SetTrigger(REC_MARK_TRIGGER, ON);
                    }

                } else if ((opCode == TD_OPCODE) || (opCode == TDM_OPCODE)) {
                    if (!ReadMemory(OR1_MAR)) break;
                    SaveMAR(OR1_MAR);

                } else if ((opCode == LD_OPCODE) || (opCode == LDM_OPCODE) ||
                           ((opCode == FDIV_OPCODE) && (fpMode == FP_LOAD_DIVIDEND))) {
                    if (!ReadMemory(OR1_MAR)) break;
                    IncrementMAR(OR1_MAR, -1);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }

                } else if (opCode == TNS_OPCODE) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        if (TestTrigger(TC_1_TRIGGER)) {
                            SetTrigger(TC_1_TRIGGER, OFF);
                            if (!ReadMemory(OR1_MAR)) break;
                            SaveMAR(OR1_MAR);
                        } else {
                            SetTrigger(TC_1_TRIGGER, ON);
                            if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                                SetMDRFlag(TRUE);
                            }
                            if (!WriteMemory(OR1_MAR)) break;
                            IncrementMAR(OR1_MAR, -1);
                        }
                    } else {
                        if (TestTrigger(TC_1_TRIGGER)) {
                            SetTrigger(TC_1_TRIGGER, OFF);
                            if (!ReadMemory(OR1_MAR)) break;
                            SaveMAR(OR1_MAR);
                            if (mdr.digit.flag) {
                                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                            }
                        } else {
                            SetTrigger(TC_1_TRIGGER, ON);
                            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                                SetMDRFlag(TRUE);
                            }
                            if (!WriteMemory(OR1_MAR)) break;
                            IncrementMAR(OR1_MAR, -1);
                        }
                    }

                } else if (opCode == TNF_OPCODE) {
                    if (!TestTrigger(TC_1_TRIGGER)) {
                        if (!ReadMemory(OR1_MAR)) break;
                        if (!TestTrigger(FIRST_CYCLE_TRIGGER) && mdr.digit.flag) {
                            SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        }
                        IncrementMAR(OR1_MAR, -1);
                    }

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE)) {
                    if (!ReadMemory(OR1_MAR)) break;
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        if (mdr.digit.flag) {
                            SetTrigger(HP_TRIGGER, ON);
                        }
                    } else {
                        if (mdr.digit.flag) {
                            SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        }
                    }
                    IncrementMAR(OR1_MAR, -1);

                } else if (opCode == FMUL_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    if (!TestTrigger(FIRST_CYCLE_TRIGGER) && mdr.digit.flag) {
                        if (TestTrigger(MULT_CORRECT_TRIGGER)) {
                            mdr.digit.flag = 0;
                            SetTrigger(MULT_CORRECT_TRIGGER, OFF);
                        } else {
                            SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        }
                    }
                    IncrementMAR(OR1_MAR, -1);

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_PRODUCT_TRANSMIT)) {
                    if (!ReadMemory(OR1_MAR)) break;
                    if (!TestTrigger(FIRST_CYCLE_TRIGGER) && mdr.digit.flag) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }
                    IncrementMAR(OR1_MAR, -1);

                } else if (opCode == FSR_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    IncrementMAR(OR1_MAR, -1);
                    if (mdr.digit.flag && !TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }

                } else if (opCode == FSL_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                }

                // Set next cycle
                cycle = 27;
                break;

            case 27:    // E-27

                // Process operation
                if ((opCode == TF_OPCODE) || (opCode == TFM_OPCODE) || (opCode == BT_OPCODE) || (opCode == BTM_OPCODE)) {
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);

                } else if ((opCode == TFL_OPCODE) || (opCode == BTFL_OPCODE)) {
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);
                    if (!TestTrigger(L1_MODULO_TRIGGER) && !TestTrigger(L2_MODULO_TRIGGER)) {
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    }

                } else if (opCode == TR_OPCODE) {
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, 1);
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);

                } else if ((opCode == TD_OPCODE) || (opCode == TDM_OPCODE)) {
                    if (!WriteMemory(OR2_MAR)) break;
                    SaveMAR(OR2_MAR);

                } else if ((opCode == LD_OPCODE) || (opCode == LDM_OPCODE) ||
                           ((opCode == FDIV_OPCODE) && (fpMode == FP_LOAD_DIVIDEND))) {
                    if (mdr.digit.flag && TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(DIV_SIGN_TRIGGER, ON);
                        SetMDRFlag(FALSE);
                    }
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    SetTrigger(CYCLE_CTRL_TRIGGER, OFF);

                } else if (opCode == TNS_OPCODE) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        if (TestTrigger(TC_1_TRIGGER)) {
                            if (!ReadMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, -1);
                            SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        } else {
                            if (!ReadPairMemory(OR2_MAR, ODD)) break;
                            IncrementMAR(OR2_MAR, -1);
                            if ((mbr.digitEven.value == 5) || (mbr.digitEven.value == 2) ||
                                (mbr.digitEven.value == 1)) {
                                SetTrigger(FIELD_MK_2_TRIGGER, ON);
                            }
                        }
                    } else {
                        if (TestTrigger(TC_1_TRIGGER)) {
                            if (!ReadMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, -1);
                        } else {
                            if (!ReadPairMemory(OR2_MAR, ODD)) break;
                            IncrementMAR(OR2_MAR, -1);
                        }
                    }

                } else if (opCode == TNF_OPCODE) {
                    if (!TestTrigger(TC_1_TRIGGER)) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && mdr.digit.flag) {
                            SetTrigger(FIELD_MK_2_TRIGGER, ON);
                        }
                        SetMDRFlag(FALSE);
                        if (!WriteMemory(OR2_MAR)) break;
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(TC_1_TRIGGER, ON);
                    } else {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER)) {
                            SetMDR(5);
                        } else {
                            SetMDR(7);
                        }
                        if (!WriteMemory(OR2_MAR)) break;
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(TC_1_TRIGGER, OFF);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                        SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                    }

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE)) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        if (opCode == FADD_OPCODE) {
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                        SetMDRFlag(!TestTrigger(HP_TRIGGER));
                        if (!WriteMemory(OR2_MAR)) break;
                        IncrementMAR(OR2_MAR, -1);
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    } else {
                        if (!WriteMemory(OR2_MAR)) break;
                        IncrementMAR(OR2_MAR, -1);
                    }

                } else if (opCode == FMUL_OPCODE) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetMDRFlag(!TestTrigger(HP_TRIGGER));
                        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    }
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_PRODUCT_TRANSMIT)) {
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);

                } else if (opCode == FSR_OPCODE) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetMDRFlag(TestTrigger(SCAN_MINUS_TRIGGER));
                    }
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR2_MAR, -1);
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);

                } else if (opCode == FSL_OPCODE) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetMDRFlag(TRUE);
                    }
                    bool lastDigit = (mars[OR1_MAR].value == mars[PR1_MAR].value);
                    if (!WriteMemory(OR2_MAR)) break;
                    IncrementMAR(OR1_MAR, 1);
                    IncrementMAR(OR2_MAR, 1);
                    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                    if (lastDigit) {
                        fpMode = FP_FSL_ZERO_FILL;
                    }
                }

                // Set next cycle
                if ((opCode == TD_OPCODE) || (opCode == TDM_OPCODE)) {
                    cycle = 1;

                } else if ((opCode == TF_OPCODE)  || (opCode == TFM_OPCODE) || (opCode == BT_OPCODE) || (opCode == BTM_OPCODE) ||
                           (opCode == TFL_OPCODE) || (opCode == BTFL_OPCODE)) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if (opCode == TR_OPCODE) {
                    if (TestTrigger(REC_MARK_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if ((opCode == LD_OPCODE) || (opCode == LDM_OPCODE)) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        cycle = 28;
                    } else {
                        cycle = 26;
                    }

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_LOAD_DIVIDEND)) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        fpMode = FP_DIVIDE_ENTRY;
                        SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                        SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                        SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                        cycle = 24;
                    } else {
                        cycle = 26;
                    }

                } else if (opCode == TNS_OPCODE) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER) && TestTrigger(TC_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if (opCode == TNF_OPCODE) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(TC_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if ((opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE)) {
                    SetTrigger(FP_EXIT_TRIGGER, TestTrigger(FIELD_MK_1_TRIGGER));
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if (opCode == FMUL_OPCODE) {
                    SetTrigger(FP_EXIT_TRIGGER, TestTrigger(FIELD_MK_1_TRIGGER));
                    if (TestTrigger(FIELD_MK_1_TRIGGER) && !TestTrigger(MULT_CORRECT_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if ((opCode == FDIV_OPCODE) && (fpMode == FP_PRODUCT_TRANSMIT)) {
                    SetTrigger(FP_EXIT_TRIGGER, TestTrigger(FIELD_MK_1_TRIGGER));
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 26;
                    }

                } else if (opCode == FSR_OPCODE) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        fpMode = FP_FSR_ZERO_FILL;
                        SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                        cycle = 24;
                    } else {
                        cycle = 26;
                    }

                } else if (opCode == FSL_OPCODE) {
                    if (fpMode == FP_FSL_ZERO_FILL) {
                        cycle = 24;
                    } else {
                        cycle = 26;
                    }
                }
                break;

            case 28:    // E-28  <=  BD, BNF, BNG, BNR, CF, MF, SF

                // Process operation
                if ((opCode == SF_OPCODE) || (opCode == CF_OPCODE)) {
                    if (!ReadMemory(OR2_MAR)) break;
                    SaveMAR(OR2_MAR);

                } else if (opCode == BD_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    SaveMAR(OR1_MAR);
                    if (mdr.digit.value != 0) {
                        SetTrigger(DIGIT_TRIGGER, ON);
                    }

                } else if (opCode == BNF_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    SaveMAR(OR1_MAR);
                    if (mdr.digit.flag) {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                    }

                } else if (opCode == BNR_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    SaveMAR(OR1_MAR);
                    if ((mdr.digit.value == RECORD_MARK) || (mdr.digit.value == RECORD_GROUP_MARK) ||
                        (mdr.digit.value == GROUP_MARK)) {
                        SetTrigger(REC_MARK_TRIGGER, ON);
                    }

                } else if (opCode == BNG_OPCODE) {
                    if (!ReadMemory(OR1_MAR)) break;
                    SaveMAR(OR1_MAR);
                    if ((mdr.digit.value == GROUP_MARK) || (mdr.digit.value == RECORD_GROUP_MARK)) {
                        SetTrigger(REC_MARK_TRIGGER, ON);
                    }

                } else if ((opCode == LD_OPCODE) || (opCode == LDM_OPCODE)) {
                    if (!ReadMemory(PR1_MAR)) break;
                    SaveMAR(PR1_MAR);
                    SaveMAR(OR2_MAR);

                } else if (opCode == MF_OPCODE) {
                    if (TestTrigger(TC_1_TRIGGER)) {
                        SetTrigger(TC_1_TRIGGER, OFF);
                        if (!ReadMemory(OR1_MAR)) break;
                        SaveMAR(OR1_MAR);
                        if (mdr.digit.flag) {
                            SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        }
                    } else {
                        SetTrigger(TC_1_TRIGGER, ON);
                        if (!ReadMemory(OR2_MAR)) break;
                        SaveMAR(OR2_MAR);
                    }
                }

                // Set next cycle
                cycle = 29;
                break;

            case 29:    // E-29

                // Process operation
                if (opCode == SF_OPCODE) {
                    mdr.digit.flag = 1;
                    if (!WriteMemory(OR2_MAR)) break;
                    SaveMAR(OR2_MAR);

                } else if (opCode == CF_OPCODE) {
                    mdr.digit.flag = 0;
                    if (!WriteMemory(OR2_MAR)) break;
                    SaveMAR(OR2_MAR);

                } else if ((opCode == LD_OPCODE) || (opCode == LDM_OPCODE)) {
                    SetMDRFlag(TestTrigger(DIV_SIGN_TRIGGER));
                    if (!WriteMemory(OR2_MAR)) break;
                    SaveMAR(OR2_MAR);

                } else if (opCode == MF_OPCODE) {
                    if (TestTrigger(TC_1_TRIGGER)) {
                        if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                            SetMDRFlag(TRUE);
                        } else {
                            SetMDRFlag(FALSE);
                        }
                        if (!WriteMemory(OR2_MAR)) break;
                        SaveMAR(OR2_MAR);
                    } else {
                        SetMDRFlag(FALSE);
                        if (!WriteMemory(OR1_MAR)) break;
                        SaveMAR(OR1_MAR);
                    }
                }

                // Set next cycle
                if ((opCode == SF_OPCODE) || (opCode == CF_OPCODE) || (opCode == LD_OPCODE) || (opCode == LDM_OPCODE)) {
                    cycle = 1;

                } else if (opCode == BD_OPCODE) {
                    if (TestTrigger(DIGIT_TRIGGER)) {
                        cycle = 18;
                    } else {
                        cycle = 1;
                    }

                } else if (opCode == BNF_OPCODE) {
                    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 18;
                    }

                } else if ((opCode == BNR_OPCODE) || (opCode == BNG_OPCODE)) {
                    if (TestTrigger(REC_MARK_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 18;
                    }

                } else if (opCode == MF_OPCODE) {
                    if (TestTrigger(TC_1_TRIGGER)) {
                        cycle = 1;
                    } else {
                        cycle = 28;
                    }
                }
                break;

            case 30:    // E-30  <=  DN, WA, WN

                // Process operation
                if ((ioState == RUNNING_IO_STATE) ||
                    ((ioState == ABORTED_IO_STATE) && ((ioType == LOAD_IO) || (ioType == DNCD_IO) ||
                                                       (ioType == RNCD_IO) || (ioType == RACD_IO) ||
                                                       (ioType == WNCD_IO) || (ioType == WACD_IO)))) {

                    switch (ioType) {
    
                        case INSERT_IO:
                            chr = ReadTYChar();
                            if (chr < 32) break;
                            value = numericTYDigits[((int)chr & 0x7f) - 32];
                            if (value == -1) {
                                (void)printf("Invalid numeric character: 0x%02x\n", chr);
                                SetTrigger(RD_CHK_TRIGGER, ON);
                                value = 0;
                            } else if (value == -2) {
                                EndIOInstruction();
                                runState = RUNNING_STATE;
                                SetTrigger(INSERT_TRIGGER, OFF);
                                SetTrigger(INSERT_2_TRIGGER, OFF);
                                SetTrigger(STOP_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                break;
                            } else if (value == -3) {
                                break;
                            }
                            SetTrigger(IO_FLAG_TRIGGER, (value & FLAG_MASK) ? ON : OFF);
                            SetMDR(value);
                            if (!WriteMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            if (mars[OR2_MAR].value == 100) {
                                EndIOInstruction();
                                runState = SINGLE_INSTRUCTION_STATE;
                                SetTrigger(INSERT_TRIGGER, OFF);
                                SetTrigger(INSERT_2_TRIGGER, OFF);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                            }
                            break;
    
                        case LOAD_IO:
                            SetTrigger(RDR_FEED_TRIGGER, OFF);
                            chr = ReadCDChar();
                            if (chr < 32) break;
                            value = numericCDDigits[((int)chr & 0x7f) - 32];
                            if (value < 0) {
                                (void)printf("Invalid numeric character: 0x%02x\n", chr);
                                SetTrigger(RD_CHK_TRIGGER, ON);
                                value = 0;
                            }
                            SetMDR(value);
                            if (!WriteMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            if (++ioCounter == NUM_CARD_POS) {
                                EndIOInstruction();
                                runState = RUNNING_STATE;
                                SetTrigger(INSERT_TRIGGER, OFF);
                                SetTrigger(INSERT_2_TRIGGER, OFF);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                if (readerLastCard) {
                                    SetTrigger(LAST_CARD_TRIGGER, ON);
                                }
                            }
                            break;
    
                        case DNTY_IO:
                            if (!ReadMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            temp = (mdr.digit.flag << 4) | mdr.digit.value;
                            chr = dumpTYChars[temp];
                            if (chr == 0) {
                                WriteTYChar(PROTOCOL_INVALID_CHARACTER);
                                SetTrigger(WR_CHK_TRIGGER, ON);
                            } else {
                                WriteTYChar(chr);
                            }
                            if ((mars[OR2_MAR].value % 20000) == 0) {
                                EndIOInstruction();
                                SetTrigger(MEM_OFLOW_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                            }
                            break;
    
                        case RNTY_IO:
                            chr = ReadTYChar();
                            if (chr < 32) break;
                            value = numericTYDigits[((int)chr & 0x7f) - 32];
                            if (value == -1) {
                                (void)printf("Invalid numeric character: 0x%02x\n", chr);
                                SetTrigger(RD_CHK_TRIGGER, ON);
                                value = 0;
                            } else if (value == -2) {
                                EndIOInstruction();
                                runState = RUNNING_STATE;
                                SetTrigger(STOP_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                break;
                            } else if (value == -3) {
                                break;
                            }
                            SetTrigger(IO_FLAG_TRIGGER, (value & FLAG_MASK) ? ON : OFF);
                            SetMDR(value);
                            if (!WriteMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            break;
    
                        case RATY_IO:
                            chr = ReadTYChar();
                            if (chr < 32) break;
                            value = alphamericTYDigits[((int)chr & 0x7f) - 32];
                            if (value == -1) {
                                (void)printf("Invalid alphameric character: 0x%02x\n", chr);
                                SetTrigger(RD_CHK_TRIGGER, ON);
                                value = 0;
                            } else if (value == -2) {
                                EndIOInstruction();
                                runState = RUNNING_STATE;
                                SetTrigger(STOP_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                break;
                            } else if (value == -3) {
                                break;
                            }
                            if (!WritePairMemory(OR2_MAR, value, ODD)) break;
                            IncrementMAR(OR2_MAR, 2);
                            break;
    
                        case WNTY_IO:
                            if (!ReadMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            temp = (mdr.digit.flag << 4) | mdr.digit.value;
                            chr = numericTYChars[temp];
                            if (chr == '#') {
                                EndIOInstruction();
                                SetTrigger(REC_MARK_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                break;
                            } else if (chr == 0) {
                                WriteTYChar(PROTOCOL_INVALID_CHARACTER);
                                SetTrigger(WR_CHK_TRIGGER, ON);
                            } else {
                                WriteTYChar(chr);
                            }
                            break;
    
                        case WATY_IO:
                            if (!ReadPairMemory(OR2_MAR, ODD)) break;
                            IncrementMAR(OR2_MAR, 2);
                            temp = (mbr.digitEven.value << 4) | mbr.digitOdd.value;
                            chr = alphamericTYChars[temp];
                            if (chr == '#') {
                                EndIOInstruction();
                                SetTrigger(REC_MARK_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                break;
                            } else if (chr == 0) {
                                WriteTYChar(PROTOCOL_INVALID_CHARACTER);
                                SetTrigger(WR_CHK_TRIGGER, ON);
                            } else {
                                WriteTYChar(chr);
                            }
                            break;
    
                        case DNCD_IO:
                            if (!ReadMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            SetTrigger(PCH_FEED_TRIGGER, OFF);
                            temp = (mdr.digit.flag << 4) | mdr.digit.value;
                            chr = dumpCDChars[temp];
                            if (chr == 0) {
                                WriteCDChar(PROTOCOL_INVALID_CHARACTER);
                                SetTrigger(WR_CHK_TRIGGER, ON);
                            } else {
                                WriteCDChar(chr);
                            }
                            if ((mars[OR2_MAR].value % 20000) == 0) {
                                SetTrigger(MEM_OFLOW_TRIGGER, ON);
                            }
                            if (++ioCounter == NUM_CARD_POS) {
                                EndIOInstruction();
                                if (!TestTrigger(MEM_OFLOW_TRIGGER)) {
                                    BeginIOInstruction(DNCD_IO);
                                    if (!punchReady) SetLight(PUNCH_NO_FEED_LIGHT, ON);
                                } else {
                                    SetTrigger(DISCN_GATE_TRIGGER, ON);
                                    SetTrigger(IO_EXIT_TRIGGER, ON);
                                    SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                    SetTrigger(IO_HOLD_TRIGGER, OFF);
                                }
                            }
                            break;
    
                        case RNCD_IO:
                            SetTrigger(RDR_FEED_TRIGGER, OFF);
                            chr = ReadCDChar();
                            if (chr < 32) break;
                            value = numericCDDigits[((int)chr & 0x7f) - 32];
                            if (value < 0) {
                                (void)printf("Invalid numeric character: 0x%02x\n", chr);
                                SetTrigger(RD_CHK_TRIGGER, ON);
                                value = 0;
                            }
                            SetMDR(value);
                            if (!WriteMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            if (++ioCounter == NUM_CARD_POS) {
                                EndIOInstruction();
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                if (readerLastCard) {
                                    SetTrigger(LAST_CARD_TRIGGER, ON);
                                }
                            }
                            break;
    
                        case RACD_IO:
                            SetTrigger(RDR_FEED_TRIGGER, OFF);
                            chr = ReadCDChar();
                            if (chr < 32) break;
                            value = alphamericCDDigits[((int)chr & 0x7f) - 32];
                            if (value < 0) {
                                (void)printf("Invalid alphameric character: 0x%02x\n", chr);
                                SetTrigger(RD_CHK_TRIGGER, ON);
                                value = 0;
                            }
                            if (!WritePairMemory(OR2_MAR, value, ODD)) break;
                            IncrementMAR(OR2_MAR, 2);
                            if (++ioCounter == NUM_CARD_POS) {
                                EndIOInstruction();
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                                if (readerLastCard) {
                                    SetTrigger(LAST_CARD_TRIGGER, ON);
                                }
                            }
                            break;
    
                        case WNCD_IO:
                            if (!ReadMemory(OR2_MAR)) break;
                            IncrementMAR(OR2_MAR, 1);
                            SetTrigger(PCH_FEED_TRIGGER, OFF);
                            temp = (mdr.digit.flag << 4) | mdr.digit.value;
                            chr = numericCDChars[temp];
                            if (chr == 0) {
                                WriteCDChar(PROTOCOL_INVALID_CHARACTER);
                                SetTrigger(WR_CHK_TRIGGER, ON);
                            } else {
                                WriteCDChar(chr);
                            }
                            if (++ioCounter == NUM_CARD_POS) {
                                EndIOInstruction();
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                            }
                            break;
    
                        case WACD_IO:
                            if (!ReadPairMemory(OR2_MAR, ODD)) break;
                            IncrementMAR(OR2_MAR, 2);
                            SetTrigger(PCH_FEED_TRIGGER, OFF);
                            temp = (mbr.digitEven.value << 4) | mbr.digitOdd.value;
                            chr = alphamericCDChars[temp];
                            if (chr == 0) {
                                WriteCDChar(PROTOCOL_INVALID_CHARACTER);
                                SetTrigger(WR_CHK_TRIGGER, ON);
                            } else {
                                WriteCDChar(chr);
                            }
                            if (++ioCounter == NUM_CARD_POS) {
                                EndIOInstruction();
                                SetTrigger(DISCN_GATE_TRIGGER, ON);
                                SetTrigger(IO_EXIT_TRIGGER, ON);
                                SetTrigger(DISCN_GATE_TRIGGER, OFF);
                                SetTrigger(IO_HOLD_TRIGGER, OFF);
                            }
                            break;
                    }

                } else if (ioState == ABORTED_IO_STATE) {
                    EndIOInstruction();
                    SetTrigger(INSERT_TRIGGER, OFF);
                    SetTrigger(INSERT_2_TRIGGER, OFF);
                    SetTrigger(DISCN_GATE_TRIGGER, ON);
                    SetTrigger(IO_EXIT_TRIGGER, ON);
                    SetTrigger(DISCN_GATE_TRIGGER, OFF);
                    SetTrigger(IO_HOLD_TRIGGER, OFF);
                }

                // Set next cycle
                if ((ioState == RUNNING_IO_STATE) ||
                    ((ioState == ABORTED_IO_STATE) && ((ioType == LOAD_IO) || (ioType == DNCD_IO) ||
                                                       (ioType == RNCD_IO) || (ioType == RACD_IO) ||
                                                       (ioType == WNCD_IO) || (ioType == WACD_IO)))) {
                    SetTrigger(RSP_GATE_TRIGGER, OFF);
                    SetTrigger(IO_HOLD_TRIGGER, ON);
                    SetTrigger(IO_SYNC_TRIGGER, OFF);
                    if ((ioType == DNCD_IO) || (ioType == WNCD_IO) || (ioType == WACD_IO)) {
                        cycle = 30;
                    } else {
                        cycle = 31;
                    }
                } else {
                    SetTrigger(MEM_OFLOW_TRIGGER, OFF);
                    SetTrigger(DISCN_GATE_TRIGGER, OFF);
                    SetTrigger(RSP_GATE_TRIGGER, OFF);
                    SetTrigger(RW_CALL_TRIGGER, OFF);
                    SetTrigger(IO_EXIT_TRIGGER, ON);
                    SetTrigger(IO_FLAG_TRIGGER, OFF);
                    SetTrigger(IO_SYNC_TRIGGER, OFF);
                    cycle = 1;
                }
                break;

            case 31:    // E-31  <=  RA, RN

                // Read memory per OR2
                if (!ReadMemory(OR2_MAR)) break;
                SaveMAR(OR2_MAR);

                // Set next cycle
                cycle = 30;
                break;

            case 32:    // E-32  <=  LD, LDM, M, MM

                // Initialize on first entry
                if (!TestTrigger(FIRST_CYCLE_TRIGGER)) {
                    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                    SetTrigger(HP_TRIGGER, ON);
                    if ((opCode == M_OPCODE) || (opCode == MM_OPCODE) || (opCode == FMUL_OPCODE)) {
                        SetTrigger(EZ_TRIGGER, ON);
                    }
                    SetMAR(PR1_MAR, 80);
                }

                // Clear memory locations 00080 - 0099
                if (!ReadPairMemory(PR1_MAR, EVEN)) break;
                if (!TestTrigger(CYCLE_CTRL_TRIGGER)) {
                    IncrementMAR(PR1_MAR, 2);
                } else {
                    IncrementMAR(PR1_MAR, 1);
                }
                ClearMBR();
                if (!WritePairMemory(MAR_MAR, 0, EVEN)) break;
                if (mars[PR1_MAR].value == 98) {
                    SetTrigger(CYCLE_CTRL_TRIGGER, ON);
                }

                // Set next cycle
                if (mars[PR1_MAR].value < 99) {
                    cycle = 32;

                } else if ((opCode == M_OPCODE) || (opCode == MM_OPCODE) || (opCode == FMUL_OPCODE)) {
                    cycle = 33;

                } else /* ((opCode == LD_OPCODE) || (opCode == LDM_OPCODE)) */{
                    cycle = 26;
                }
                break;

            case 33:    // E-33

                // Read multiplier digit
                if (!ReadMemory(OR1_MAR)) break;
                IncrementMAR(OR1_MAR, -1);
                SetMQR(mdr.digit.value);
                mqr.value = mqr.digit.value;

                // Process operation
                if (mdr.digit.flag) {
                    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                        SetTrigger(HP_TRIGGER, OFF);
                    } else {
                        SetTrigger(FIELD_MK_1_TRIGGER, ON);
                        SetTrigger(CYCLE_CTRL_TRIGGER, ON);
                    }
                }
                if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                    SetTrigger(INCR_TRIGGER, OFF);
                    SetTrigger(DECR_TRIGGER, ON);
                    SetTrigger(PLUS_2_TRIGGER, OFF);
                }
                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                SetTrigger(MULTIPLY_UNITS_TRIGGER, ON);

                // Set next cycle
                cycle = 34;
                break;

            case 34:    // E-34

                // Read multiplicand digit
                if (TestTrigger(MULTIPLY_UNITS_TRIGGER)) {
                    if (!ReadMemory(OR2_MAR)) break;
                    SaveMAR(OR2_MAR);
                    SaveMAR(OR3_MAR);
                    IncrementMAR(OR3_MAR, -1);
                } else {
                    if (!ReadMemory(OR3_MAR)) break;
                    IncrementMAR(OR3_MAR, -1);
                }

                // Process operation
                if (mdr.digit.flag) {
                    if (TestTrigger(MULTIPLY_UNITS_TRIGGER)) {
                        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                            SetTrigger(HP_TRIGGER, !TestTrigger(HP_TRIGGER));
                        }
                    } else {
                        SetTrigger(FIELD_MK_2_TRIGGER, ON);
                    }
                }

                // Set next cycle
                cycle = 35;
                break;

            case 35:    // E-35

                // Form multiply table lookup address
                if ((mqr.digit.value > 9) || (mdr.digit.value > 9)) {
                    SetTrigger(MAR_CHK_TRIGGER, ON);
                    break;
                }
                temp = 2 * mqr.digit.value;
                SetMAR(MAR_MAR, 100 + 100 * (temp / 10) + 10 * mdr.digit.value + (temp % 10));

                // Read product digits
                if (!ReadPairMemory(MAR_MAR, EVEN)) break;
                SetDR(mbr.digitOdd.value, mbr.digitEven.value);

                // Set auxiliary triggers
                SetTrigger(CARRY_IN_TRIGGER, OFF);
                SetTrigger(CARRY_OUT_TRIGGER, OFF);

                // Set next cycle
                cycle = 36;
                break;

            case 36:    // E-36

                // Read product area 1st digit
                if (TestTrigger(MULTIPLY_UNITS_TRIGGER)) {
                    if (!ReadMemory(PR1_MAR)) break;
                    IncrementMAR(PR1_MAR, -1);
                    SaveMAR(PR2_MAR);
                    SetTrigger(MULTIPLY_UNITS_TRIGGER, OFF);
                } else {
                    if (!ReadMemory(PR2_MAR)) break;
                    SaveMAR(PR2_MAR);
                }

                // Set next cycle
                cycle = 37;
                break;

            case 37:    // E-37

                // Form add table lookup address
                if ((mdr.digit.value > 9) || (dr.digit01.value > 9)) {
                    SetTrigger(MAR_CHK_TRIGGER, ON);
                    break;
                }
                SetMAR(MAR_MAR, 300 + 10 * mdr.digit.value + dr.digit01.value);

                // Read sum digit
                if (!ReadMemory(MAR_MAR)) break;
                SetDR(0, dr.digit10.value);

                // Set auxiliary triggers
                if (mdr.digit.flag) {
                    SetTrigger(CARRY_OUT_TRIGGER, ON);
                }
                if (mdr.digit.value != 0) {
                    SetTrigger(EZ_TRIGGER, OFF);
                }

                // Set next cycle
                cycle = 38;
                break;

            case 38:    // E-38

                // Set product sign
                if (TestTrigger(FIRST_CYCLE_TRIGGER) && !TestTrigger(HP_TRIGGER)) {
                    mdr.digit.flag = 1;
                } else {
                    mdr.digit.flag = 0;
                }

                if ((opCode == FMUL_OPCODE) && TestTrigger(FIELD_MK_1_TRIGGER) &&
                    TestTrigger(FIELD_MK_2_TRIGGER) && (dr.digit01.value == 0)) {
                    SetTrigger(EXP_MODIFY_REQD_TRIGGER, ON);
                    mdr.digit.flag = 1;
                }

                // Store 1st sum digit in product area
                if (!WriteMemory(PR2_MAR)) break;
                IncrementMAR(PR2_MAR, -1);
                LoadMAR(PR2_MAR);
                SaveMAR(PR3_MAR);

                // Set auxiliary triggers
                if (TestTrigger(CARRY_OUT_TRIGGER)) {
                    SetTrigger(CARRY_IN_TRIGGER, ON);
                }

                // Set next cycle
                cycle = 39;
                break;

            case 39:    // E-39

                // Read product area 2nd, 3rd, ... digit
                if (!ReadMemory(PR3_MAR)) break;
                SaveMAR(PR3_MAR);

                // Set auxiliary triggers
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                SetTrigger(CARRY_OUT_TRIGGER, OFF);
                SetTrigger(CYCLE_CTRL_TRIGGER, OFF);

                // Set next cycle
                cycle = 40;
                break;

            case 40:    // E-40

                // Form add table lookup address
                if ((mdr.digit.value <= 9) && (dr.digit01.value <= 9)) {
                    SetMAR(MAR_MAR, 300 + 10 * mdr.digit.value +
                           (dr.digit01.value + TestTrigger(CARRY_IN_TRIGGER)) % 10);
                } else {
                    runState = CHECK_STOP_STATE;
                    break;
                }

                // Read sum digit
                if (!ReadMemory(MAR_MAR)) break;

                // Set auxiliary triggers
                if (mdr.digit.flag || ((dr.digit01.value == 9) && TestTrigger(CARRY_IN_TRIGGER))) {
                    SetTrigger(CARRY_OUT_TRIGGER, ON);
                }
                if (mdr.digit.value != 0) {
                    SetTrigger(EZ_TRIGGER, OFF);
                }
                SetTrigger(CARRY_IN_TRIGGER, OFF);
                SetDR(dr.digit10.value, 0);

                // Set next cycle
                cycle = 41;
                break;

            case 41:    // E-41

                // Set auxiliary triggers
                if ((opCode == FMUL_OPCODE) && TestTrigger(FIELD_MK_1_TRIGGER) &&
                    TestTrigger(FIELD_MK_2_TRIGGER) && TestTrigger(EXP_MODIFY_REQD_TRIGGER) &&
                    (mdr.digit.value != 0)) {
                    SetTrigger(EXP_MODIFY_REQD_TRIGGER, OFF);
                    SetTrigger(MULT_CORRECT_TRIGGER, ON);
                }

                // Set end of product field mark
                if (TestTrigger(FIELD_MK_1_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER)) {
                    mdr.digit.flag = 1;
                } else {
                    mdr.digit.flag = 0;
                }

                // Store 2nd, 3rd, ... sum digit in product area
                if (!WriteMemory(PR3_MAR)) break;
                IncrementMAR(PR3_MAR, -1);

                // Set auxiliary triggers
                if (TestTrigger(CARRY_OUT_TRIGGER)) {
                    SetTrigger(CARRY_IN_TRIGGER, ON);
                }

                // Set next cycle
                if (TestTrigger(CARRY_OUT_TRIGGER)) {
                    cycle = 39;
                } else if (TestTrigger(FIELD_MK_2_TRIGGER)) {
                    cycle = TestTrigger(FIELD_MK_1_TRIGGER) ? 19 : 33;
                } else {
                    cycle = 34;
                }
                break;

            case 42:    // E-42

                // Process operation
                SetMDR(mqr.value);
                if (TestTrigger(DIV_1_CYCLE_TRIGGER)) {
                    SetMDRFlag(TRUE);
                }
                if (TestTrigger(DIV_LAST_CYC_TRIGGER) && !TestTrigger(HP_TRIGGER)) {
                    SetMDRFlag(TRUE);
                }
                if (!WriteMemory(OR2_MAR)) break;
                SaveMAR(OR2_MAR);
                if (mqr.value != 0) {
                    SetTrigger(EZ_TRIGGER, OFF);
                }

                // Set next cycle
                cycle = 43;
                break;

            case 43:    // E-43

                // Process operation
                LoadMAR(OR3_MAR);
                IncrementMAR(OR3_MAR, 1);
                ClearMQR();
                SetTrigger(DIV_1_CYCLE_TRIGGER, OFF);

                // Set next cycle
                if (TestTrigger(DIV_LAST_CYC_TRIGGER)) {
                    if (opCode == FDIV_OPCODE) {
                        if (TestTrigger(EZ_TRIGGER)) {
                            SetTrigger(UNFLO_ZERO_TRIGGER, ON);
                            SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
                            SetTrigger(HP_TRIGGER, OFF);
                        }
                        fpMode = FP_EXP_MODIFY_ENTRY;
                        cycle = 24;
                    } else {
                        cycle = 1;
                    }
                } else {
                    cycle = 44;
                }
                break;

            case 44:    // E-44

                // Process operation
                LoadMAR(OR3_MAR);
                SaveMAR(OR2_MAR);
                if ((mar.digit10000.value == 0) &&
                    (mar.digit00010.value == 9) &&
                    (mar.digit00001.value == 9)) {
                    SetTrigger(DIV_LAST_CYC_TRIGGER, ON);
                }
                SetTrigger(INCR_TRIGGER, OFF);
                SetTrigger(DECR_TRIGGER, ON);
                SetTrigger(PLUS_2_TRIGGER, OFF);
                SetTrigger(BYPASS_TRIGGER, OFF);
                SetTrigger(DIV_ADD_TRIGGER, !TestTrigger(CARRY_OUT_TRIGGER));

                // Set next cycle
                cycle = 45;
                break;

            case 45:    // E-45

                // Process operation
                LoadMAR(PR1_MAR);
                SaveMAR(OR1_MAR);
                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                if (mqr.digit.value == 10) {
                    SetTrigger(ARITH_CHK_TRIGGER, ON);
                }

                // Set next cycle
                if (mqr.digit.value == 10) {
                    cycle = 1;
                } else {
                    cycle = 11;
                }
                break;

            case 46:    // E-46, IA-1  <=  Indirect Addressing

                // Process operation
                if (!TestTrigger(P_Q_TRIGGER) && !TestTrigger(NEXT_IA_TRIGGER)) {
                    SetTrigger(IA_TRIGGER, OFF);
                    SetTrigger(I_TIME_TRIGGER, ON);
                }

                // Set next cycle
                if (!TestTrigger(P_Q_TRIGGER) && !TestTrigger(IA_TRIGGER)) {
                    cycle = 8;
                } else {
                    cycle = 47;
                }
                break;

            case 47:    // E-47, IA-2

                // Process operation
                if (TestTrigger(P_Q_TRIGGER)) {
                    if (!ReadPairMemory(OR2_MAR, ANY)) break;
                    SaveMAR(PR3_MAR);
                    IncrementMAR(PR3_MAR, -2);
                    if (mars[OR2_MAR].value & 0x1) {
                        SetDigit(&mars[OR2_MAR].digit00001, mbr.digitOdd.value);
                        CopyDigit(&mars[OR3_MAR].digit00001, &mars[OR2_MAR].digit00001);
                        SetDigit(&mars[OR2_MAR].digit00010, mbr.digitEven.value);
                        CopyDigit(&mars[OR3_MAR].digit00010, &mars[OR2_MAR].digit00010);
                        SetTrigger(NEXT_IA_TRIGGER, mbr.digitOdd.flag);
                    } else {
                        SetDigit(&mars[OR2_MAR].digit00001, mbr.digitEven.value);
                        CopyDigit(&mars[OR3_MAR].digit00001, &mars[OR2_MAR].digit00001);
                        SetTrigger(NEXT_IA_TRIGGER, mbr.digitEven.flag);
                    }
                } else {
                    if (!ReadPairMemory(OR1_MAR, ANY)) break;
                    SaveMAR(PR3_MAR);
                    IncrementMAR(PR3_MAR, -2);
                    if (mars[OR1_MAR].value & 0x1) {
                        SetDigit(&mars[OR1_MAR].digit00001, mbr.digitOdd.value);
                        CopyDigit(&mars[PR1_MAR].digit00001, &mars[OR1_MAR].digit00001);
                        SetDigit(&mars[OR1_MAR].digit00010, mbr.digitEven.value);
                        CopyDigit(&mars[PR1_MAR].digit00010, &mars[OR1_MAR].digit00010);
                        SetTrigger(NEXT_IA_TRIGGER, mbr.digitOdd.flag);
                    } else {
                        SetDigit(&mars[OR1_MAR].digit00001, mbr.digitEven.value);
                        CopyDigit(&mars[PR1_MAR].digit00001, &mars[OR1_MAR].digit00001);
                        SetTrigger(NEXT_IA_TRIGGER, mbr.digitEven.flag);
                    }
                }

                // Set next cycle
                cycle = 48;
                break;

            case 48:    // E-48, IA-3

                // Process operation
                if (!ReadPairMemory(PR3_MAR, ANY)) break;
                IncrementMAR(PR3_MAR, -2);
                if (TestTrigger(P_Q_TRIGGER)) {
                    if (mars[PR3_MAR].value & 0x1) {
                        SetDigit(&mars[OR2_MAR].digit00100, mbr.digitOdd.value);
                        CopyDigit(&mars[OR3_MAR].digit00100, &mars[OR2_MAR].digit00100);
                        SetDigit(&mars[OR2_MAR].digit01000, mbr.digitEven.value);
                        CopyDigit(&mars[OR3_MAR].digit01000, &mars[OR2_MAR].digit01000);
                    } else {
                        SetDigit(&mars[OR2_MAR].digit00100, mbr.digitEven.value);
                        CopyDigit(&mars[OR3_MAR].digit00100, &mars[OR2_MAR].digit00100);
                        SetDigit(&mars[OR2_MAR].digit00010, mbr.digitOdd.value);
                        CopyDigit(&mars[OR3_MAR].digit00010, &mars[OR2_MAR].digit00010);
                    }
                } else {
                    if (mars[PR3_MAR].value & 0x1) {
                        SetDigit(&mars[OR1_MAR].digit00100, mbr.digitOdd.value);
                        CopyDigit(&mars[PR1_MAR].digit00100, &mars[OR1_MAR].digit00100);
                        SetDigit(&mars[OR1_MAR].digit01000, mbr.digitEven.value);
                        CopyDigit(&mars[PR1_MAR].digit01000, &mars[OR1_MAR].digit01000);
                    } else {
                        SetDigit(&mars[OR1_MAR].digit00100, mbr.digitEven.value);
                        CopyDigit(&mars[PR1_MAR].digit00100, &mars[OR1_MAR].digit00100);
                        SetDigit(&mars[OR1_MAR].digit00010, mbr.digitOdd.value);
                        CopyDigit(&mars[PR1_MAR].digit00010, &mars[OR1_MAR].digit00010);
                    }
                }

                // Set next cycle
                cycle = 49;
                break;

            case 49:    // E-49, IA-4

                // Process operation
                if (!ReadPairMemory(PR3_MAR, ANY)) break;
                SaveMAR(PR3_MAR);
                if (TestTrigger(P_Q_TRIGGER)) {
                    if (mars[PR3_MAR].value & 0x1) {
                        SetDigit(&mars[OR2_MAR].digit10000, mbr.digitOdd.value);
                        CopyDigit(&mars[OR3_MAR].digit10000, &mars[OR2_MAR].digit10000);
                    } else {
                        SetDigit(&mars[OR2_MAR].digit10000, mbr.digitEven.value);
                        CopyDigit(&mars[OR3_MAR].digit10000, &mars[OR2_MAR].digit10000);
                        SetDigit(&mars[OR2_MAR].digit01000, mbr.digitOdd.value);
                        CopyDigit(&mars[OR3_MAR].digit01000, &mars[OR2_MAR].digit01000);
                    }
                    if ((mars[OR2_MAR].digit10000.value <= 9) && (mars[OR2_MAR].digit01000.value <= 9) &&
                        (mars[OR2_MAR].digit00100.value <= 9) && (mars[OR2_MAR].digit00010.value <= 9) &&
                        (mars[OR2_MAR].digit00001.value <= 9)) {
                        mars[OR2_MAR].value = 10000 * mars[OR2_MAR].digit10000.value +
                                               1000 * mars[OR2_MAR].digit01000.value +
                                                100 * mars[OR2_MAR].digit00100.value +
                                                 10 * mars[OR2_MAR].digit00010.value +
                                                      mars[OR2_MAR].digit00001.value;
                        mars[OR3_MAR].value = mars[OR2_MAR].value;
                    } else {
                        mars[OR2_MAR].value = -1;
                        mars[OR3_MAR].value = -1;
                    }
                    if (!TestTrigger(NEXT_IA_TRIGGER)) {
                        SetTrigger(IA_TRIGGER, OFF);
                        SetTrigger(I_TIME_TRIGGER, ON);
                    }
                } else {
                    if (mars[PR3_MAR].value & 0x1) {
                        SetDigit(&mars[OR1_MAR].digit10000, mbr.digitOdd.value);
                        CopyDigit(&mars[PR1_MAR].digit10000, &mars[OR1_MAR].digit10000);
                    } else {
                        SetDigit(&mars[OR1_MAR].digit10000, mbr.digitEven.value);
                        CopyDigit(&mars[PR1_MAR].digit10000, &mars[OR1_MAR].digit10000);
                        SetDigit(&mars[OR1_MAR].digit01000, mbr.digitOdd.value);
                        CopyDigit(&mars[PR1_MAR].digit01000, &mars[OR1_MAR].digit01000);
                    }
                    if ((mars[OR1_MAR].digit10000.value <= 9) && (mars[OR1_MAR].digit01000.value <= 9) &&
                        (mars[OR1_MAR].digit00100.value <= 9) && (mars[OR1_MAR].digit00010.value <= 9) &&
                        (mars[OR1_MAR].digit00001.value <= 9)) {
                        mars[OR1_MAR].value = 10000 * mars[OR1_MAR].digit10000.value +
                                               1000 * mars[OR1_MAR].digit01000.value +
                                                100 * mars[OR1_MAR].digit00100.value +
                                                 10 * mars[OR1_MAR].digit00010.value +
                                                      mars[OR1_MAR].digit00001.value;
                        mars[PR1_MAR].value = mars[OR1_MAR].value;
                    } else {
                        mars[OR1_MAR].value = -1;
                        mars[PR1_MAR].value = -1;
                    }
                }

                // Set next cycle
                if (TestTrigger(P_Q_TRIGGER) && !TestTrigger(IA_TRIGGER)) {
                    cycle = 5;
                } else {
                    cycle = 46;
                }
                break;

            case 50:    // E-50

                (void)printf("Unused cycle: E-50\n");
                runState = CHECK_STOP_STATE;
                break;

            case 51:    // E-51

                (void)printf("Unused cycle: E-51\n");
                runState = CHECK_STOP_STATE;
                break;

            case 52:    // E-52

                (void)printf("Unused cycle: E-52\n");
                runState = CHECK_STOP_STATE;
                break;

            case 53:    // E-53

                (void)printf("Unused cycle: E-53\n");
                runState = CHECK_STOP_STATE;
                break;

            case 54:    // E-54

                (void)printf("Unused cycle: E-54\n");
                runState = CHECK_STOP_STATE;
                break;

            case 55:    // E-55

                (void)printf("Unused cycle: E-55\n");
                runState = CHECK_STOP_STATE;
                break;

            case 56:    // E-56  <=  K

                // End control instruction
                EndIOInstruction();

                // Set next cycle
                cycle = 1;
                break;

            // Model 2 cycles

            case 101:   // I-1
                M2StepICycle1();
                break;

            case 102:   // I-2
                M2StepICycle2();
                break;

            case 103:   // I-3
                M2StepICycle3();
                break;

            case 104:   // I-4
                M2StepICycle4();
                break;

            case 105:   // I-5
                M2StepICycle5();
                break;

            case 106:   // I-6
                M2StepICycle6();
                break;

            case 111:   // IX
                M2StepIndexing();
                break;

            case 121:   // IA-1
                M2StepIndirecting1();
                break;

            case 122:   // IA-2
                M2StepIndirecting2();
                break;

            case 123:   // IA-3
                M2StepIndirecting3();
                break;

            case 131:   // E-1
                M2StepECycle1();
                break;

            case 132:   // E-2
                M2StepECycle2();
                break;

            case 133:   // E-3
                M2StepECycle3();
                break;

            case 134:   // E-4
                M2StepECycle4();
                break;

            case 135:   // E-5
                M2StepECycle5();
                break;

            default:

                // Unused cycle
                (void)printf("Unused cycle: %d\n", cycle);
                runState = CHECK_STOP_STATE;
        }

    End_Cycle:

        // Update all display lights for this cycle
        if ((powerState == POWER_ON) || (powerState == POWER_READY)) {
            UpdateDisplay();
        }

        // Update runState as needed
        if (powerState == POWER_READY) {
            if ((runState != CHECK_STOP_STATE) && TestTrigger(MAR_CHK_TRIGGER)) {
                runState = CHECK_STOP_STATE;
                TimeLog("MAR Check Stop");
            } else if ((runState == CHECK_STOP_STATE) && (lastRunState != CHECK_STOP_STATE)) {
                TimeLog("Check Stop");
            } else if (runState == SINGLE_CYCLE_STATE) {
                runState = STOPPED_STATE;
            } else if ((runState == SINGLE_INSTRUCTION_STATE) && (cycle == i1Cycle)) {
                runState = STOPPED_STATE;
            } else if ((runState == RUNNING_STATE) && (cycle == i1Cycle)) {
                if (TestSwitch(IO_STOP_SWITCH) && (TestTrigger(RD_CHK_TRIGGER) || TestTrigger(WR_CHK_TRIGGER))) {
                    runState = STOPPED_STATE;
                    TimeLog("I/O Stop");
                }
                if (TestSwitch(OFLOW_STOP_SWITCH) && (TestTrigger(EXP_CHK_TRIGGER) || TestTrigger(ARITH_CHK_TRIGGER))) {
                    runState = STOPPED_STATE;
                    TimeLog("O'Flow Stop");
                }
            }
        }

        // Sync to cycle interval time
        if (!fastOpt) {
            syncTime += cycleTime;
            while (*counter < syncTime) {
                (void)syscall(SYS_gettid);    // ~ 0.25usec (RPi3) system call
            }
        }
    }

    (void)munmap(timerMmap, BCM2835_PAGE_SIZE);
    (void)close(timerFile);

    // End simulator thread
    pthread_exit(NULL);
}

static void InitializeSimulator(void) {
    runState = STOPPED_STATE;
    ioState = STOPPED_IO_STATE;
    ioType = NO_IO;
    cycle = i1Cycle;
    lastCycle = 0;
    ClearRegisters();
    ClearTriggers();
    if (cpuModel == 2) {
        M2ResetICycle();
        SetTrigger(IA_SEL_TRIGGER, ON);
    }
    (void)memset((void *)lastSwitches, FALSE, sizeof(lastSwitches));
    (void)memset((void *)previousLights, 0, sizeof(previousLights));
    (void)memset((void *)outputs, 0, sizeof(outputs));
}

static void ResetSimulator(void) {
    bool iaSel = FALSE;
    bool ixBand1 = FALSE;
    bool ixBand2 = FALSE;

    runState = STOPPED_STATE;
    cycle = i1Cycle;
    lastCycle = 0;
    if (cpuModel == 2) {
        iaSel = TestTrigger(IA_SEL_TRIGGER);
        ixBand1 = TestTrigger(IX_BAND_1_TRIGGER);
        ixBand2 = TestTrigger(IX_BAND_2_TRIGGER);
    }
    ClearTriggers();
    if (cpuModel == 2) {
        SetTrigger(IA_SEL_TRIGGER, iaSel);
        SetTrigger(IX_BAND_1_TRIGGER, ixBand1);
        SetTrigger(IX_BAND_2_TRIGGER, ixBand2);
        M2ResetICycle();
        M2ClearReg(&xbr);
        M2ClearXR();
    }
    SetLight(PUNCH_NO_FEED_LIGHT, OFF);
    SetLight(READER_NO_FEED_LIGHT, OFF);
    SetLight(SAVE_LIGHT, OFF);
    SetLight(INSERT_LIGHT, OFF);
    SetLight(CHECK_STOP_LIGHT, OFF);
    if (ioState != STOPPED_IO_STATE) EndIOInstruction();
    WriteCDCommand(CD_COMMAND_RESET);
}

static inline bool TestLiveSwitch(int sw) {
    // Special handling for Emergency Off switch
    if (sw == EMERGENCY_OFF_SWITCH) {
        return !inputs[sw];
    }

    return inputs[sw];
}

static inline bool TestSwitch(int sw) {
    // Special handling for momentary switches
    if ((sw == RESET_SWITCH)   || (sw == DISPLAY_MAR_SWITCH) || (sw == SAVE_SWITCH)     || (sw == INSERT_SWITCH) ||
        (sw == RELEASE_SWITCH) || (sw == START_SWITCH)       || (sw == STOP_SIE_SWITCH) || (sw == INSTANT_STOP_SCE_SWITCH)) {
        if (inputs[sw]) {
            if (!lastSwitches[sw]) {
                lastSwitches[sw] = TRUE;
                return TRUE;
            } else {
                return FALSE;
            }
        } else {
            lastSwitches[sw] = FALSE;
            return FALSE;
        }
    }

    // Special handling for Emergency Off switch
    if (sw == EMERGENCY_OFF_SWITCH) {
        return !inputs[sw];
    }

    // Toggle switches & MAR Selector
    return inputs[sw];
}

static inline void SetLight(int lite, bool offOn) {
    if (lite > 0) {
        if (offOn) {
            ++writing->indicators[lite];    // pwm light
        }
    } else {
        outputs[0 - lite] = offOn;    // gpio light
    }
}

static void UpdateDisplay(void) {
    int temp;

    // Bump the total cycle count
    ++writing->total;

    // Display the current cycle
    if (cpuModel == 1) {
        temp = cycleLightsM1[cycle];
    } else {
        temp = cycleLightsM2[cycle - 100];
    }
    if (temp >= 0) {
        SetLight(temp, ON);
    }

    // Update cycle count for all of the displayed triggers that have been on in this cycle
    for (int trigger = 0; trigger < NUM_TRIGGER_LIGHTS; ++trigger) {
        if (TestCycleTrigger(trigger)) {
            SetLight(triggerLights[trigger], ON);
        }
    }

    // Update OPERATION REGISTER cycle counts
    SetLight(OR_C0_LIGHT, opr.digit10.check);
    SetLight(OR_80_LIGHT, opr.digit10.bit8);
    SetLight(OR_40_LIGHT, opr.digit10.bit4);
    SetLight(OR_20_LIGHT, opr.digit10.bit2);
    SetLight(OR_10_LIGHT, opr.digit10.bit1);
    SetLight(OR_0C_LIGHT, opr.digit01.check);
    SetLight(OR_08_LIGHT, opr.digit01.bit8);
    SetLight(OR_04_LIGHT, opr.digit01.bit4);
    SetLight(OR_02_LIGHT, opr.digit01.bit2);
    SetLight(OR_01_LIGHT, opr.digit01.bit1);

    // Update MULTIPLIER / QUOTIENT cycle counts
    SetLight(MQ_C_LIGHT, mqr.digit.check);
    SetLight(MQ_8_LIGHT, mqr.digit.bit8);
    SetLight(MQ_4_LIGHT, mqr.digit.bit4);
    SetLight(MQ_2_LIGHT, mqr.digit.bit2);
    SetLight(MQ_1_LIGHT, mqr.digit.bit1);

    // Update SENSE AND BRANCH cycle counts
    SetLight(SAB_C0_LIGHT, sabr.digit10.check);
    SetLight(SAB_80_LIGHT, sabr.digit10.bit8);
    SetLight(SAB_40_LIGHT, sabr.digit10.bit4);
    SetLight(SAB_20_LIGHT, sabr.digit10.bit2);
    SetLight(SAB_10_LIGHT, sabr.digit10.bit1);
    SetLight(SAB_0C_LIGHT, sabr.digit01.check);
    SetLight(SAB_08_LIGHT, sabr.digit01.bit8);
    SetLight(SAB_04_LIGHT, sabr.digit01.bit4);
    SetLight(SAB_02_LIGHT, sabr.digit01.bit2);
    SetLight(SAB_01_LIGHT, sabr.digit01.bit1);

    // Update MEMORY BUFFER REGISTER cycle counts
    SetLight(MBR_EC_LIGHT, mbr.digitEven.check);
    SetLight(MBR_EF_LIGHT, mbr.digitEven.flag);
    SetLight(MBR_E8_LIGHT, mbr.digitEven.bit8);
    SetLight(MBR_E4_LIGHT, mbr.digitEven.bit4);
    SetLight(MBR_E2_LIGHT, mbr.digitEven.bit2);
    SetLight(MBR_E1_LIGHT, mbr.digitEven.bit1);
    SetLight(MBR_OC_LIGHT, mbr.digitOdd.check);
    SetLight(MBR_OF_LIGHT, mbr.digitOdd.flag);
    SetLight(MBR_O8_LIGHT, mbr.digitOdd.bit8);
    SetLight(MBR_O4_LIGHT, mbr.digitOdd.bit4);
    SetLight(MBR_O2_LIGHT, mbr.digitOdd.bit2);
    SetLight(MBR_O1_LIGHT, mbr.digitOdd.bit1);

    // Update MEMORY DATA REGISTER cycle counts
    SetLight(MDR_C_LIGHT, mdr.digit.check);
    SetLight(MDR_F_LIGHT, mdr.digit.flag);
    SetLight(MDR_8_LIGHT, mdr.digit.bit8);
    SetLight(MDR_4_LIGHT, mdr.digit.bit4);
    SetLight(MDR_2_LIGHT, mdr.digit.bit2);
    SetLight(MDR_1_LIGHT, mdr.digit.bit1);

    // Update DIGIT REGISTER cycle counts
    SetLight(DR_C0_LIGHT, dr.digit10.check);
    SetLight(DR_80_LIGHT, dr.digit10.bit8);
    SetLight(DR_40_LIGHT, dr.digit10.bit4);
    SetLight(DR_20_LIGHT, dr.digit10.bit2);
    SetLight(DR_10_LIGHT, dr.digit10.bit1);
    SetLight(DR_0C_LIGHT, dr.digit01.check);
    SetLight(DR_08_LIGHT, dr.digit01.bit8);
    SetLight(DR_04_LIGHT, dr.digit01.bit4);
    SetLight(DR_02_LIGHT, dr.digit01.bit2);
    SetLight(DR_01_LIGHT, dr.digit01.bit1);

    // Update MEMORY ADDRESS REGISTER cycle counts
    SetLight(MAR_C0000_LIGHT, mar.digit10000.check);
    SetLight(MAR_80000_LIGHT, mar.digit10000.bit8);
    SetLight(MAR_40000_LIGHT, mar.digit10000.bit4);
    SetLight(MAR_20000_LIGHT, mar.digit10000.bit2);
    SetLight(MAR_10000_LIGHT, mar.digit10000.bit1);
    SetLight(MAR_0C000_LIGHT, mar.digit01000.check);
    SetLight(MAR_08000_LIGHT, mar.digit01000.bit8);
    SetLight(MAR_04000_LIGHT, mar.digit01000.bit4);
    SetLight(MAR_02000_LIGHT, mar.digit01000.bit2);
    SetLight(MAR_01000_LIGHT, mar.digit01000.bit1);
    SetLight(MAR_00C00_LIGHT, mar.digit00100.check);
    SetLight(MAR_00800_LIGHT, mar.digit00100.bit8);
    SetLight(MAR_00400_LIGHT, mar.digit00100.bit4);
    SetLight(MAR_00200_LIGHT, mar.digit00100.bit2);
    SetLight(MAR_00100_LIGHT, mar.digit00100.bit1);
    SetLight(MAR_000C0_LIGHT, mar.digit00010.check);
    SetLight(MAR_00080_LIGHT, mar.digit00010.bit8);
    SetLight(MAR_00040_LIGHT, mar.digit00010.bit4);
    SetLight(MAR_00020_LIGHT, mar.digit00010.bit2);
    SetLight(MAR_00010_LIGHT, mar.digit00010.bit1);
    SetLight(MAR_0000C_LIGHT, mar.digit00001.check);
    SetLight(MAR_00008_LIGHT, mar.digit00001.bit8);
    SetLight(MAR_00004_LIGHT, mar.digit00001.bit4);
    SetLight(MAR_00002_LIGHT, mar.digit00001.bit2);
    SetLight(MAR_00001_LIGHT, mar.digit00001.bit1);
    SetLight(ODD_LIGHT, mar.digit00001.bit1);    // special case for ODD light
}

static inline bool ValidAddress(int addr) {
    if ((addr >= 0) && (addr < MEMORY_SIZE)) return TRUE;
    SetTrigger(MAR_CHK_TRIGGER, ON);
    return FALSE;
}

static inline bool ValidEvenAddress(int addr) {
    if ((addr >= 0) && (addr < MEMORY_SIZE) && !(addr & 0x1)) return TRUE;
    SetTrigger(MAR_CHK_TRIGGER, ON);
    return FALSE;
}

static inline bool ValidOddAddress(int addr) {
    if ((addr >= 0) && (addr < MEMORY_SIZE) && (addr & 0x1)) return TRUE;
    SetTrigger(MAR_CHK_TRIGGER, ON);
    return FALSE;
}

static bool ReadMemory(int marsId) {
    if (marsId != MAR_MAR) {
        LoadMAR(marsId);
    }
    if (!ValidAddress(mar.value)) return FALSE;
    SetTrigger(GR_50_TRIGGER, ((mar.value / 100) >= 50));
    SetMBR(memory[mar.value & 0xFFFFFFFE], memory[mar.value | 0x00000001]);
    if (mar.value & 0x1) {
        SetMDR((mbr.digitOdd.flag ? FLAG_MASK : 0) | mbr.digitOdd.value);
    } else {
        SetMDR((mbr.digitEven.flag ? FLAG_MASK : 0) | mbr.digitEven.value);
    }
    return TRUE;
}

static bool ReadPairMemory(int marsId, int align) {
    if (marsId != MAR_MAR) {
        LoadMAR(marsId);
    }
    if (align == EVEN) {
        if (!ValidEvenAddress(mar.value)) return FALSE;
    } else if (align == ODD) {
        if (!ValidOddAddress(mar.value)) return FALSE;
    } else /* align == ANY */ {
        if (!ValidAddress(mar.value)) return FALSE;
    }
    SetTrigger(GR_50_TRIGGER, ((mar.value / 100) >= 50));
    SetMBR(memory[mar.value & 0xFFFFFFFE], memory[mar.value | 0x00000001]);
    SetMDR((mbr.digitOdd.flag ? FLAG_MASK : 0) | mbr.digitOdd.value);
    return TRUE;
}

static bool WriteMemory(int marsId) {
    if (marsId != MAR_MAR) {
        LoadMAR(marsId);
    }
    if (!ValidAddress(mar.value)) return FALSE;
    SetTrigger(GR_50_TRIGGER, ((mar.value / 100) >= 50));
    if (mar.value & 0x1) {
        SetMBR(memory[mar.value & 0xFFFFFFFE], (mdr.digit.flag ? FLAG_MASK : 0) | mdr.digit.value);
        memory[mar.value] = (mbr.digitOdd.flag << 4) | (mbr.digitOdd.bit8 << 3) | (mbr.digitOdd.bit4 << 2) |
                            (mbr.digitOdd.bit2 << 1) |  mbr.digitOdd.bit1;
    } else {
        SetMBR((mdr.digit.flag ? FLAG_MASK : 0) | mdr.digit.value, memory[mar.value | 0x00000001]);
        memory[mar.value] = (mbr.digitEven.flag << 4) | (mbr.digitEven.bit8 << 3) | (mbr.digitEven.bit4 << 2) |
                            (mbr.digitEven.bit2 << 1) |  mbr.digitEven.bit1;
    }
    return TRUE;
}

static bool WritePairMemory(int marsId, int value, int align) {
    if (marsId != MAR_MAR) {
        LoadMAR(marsId);
    }
    if (align == EVEN) {
        if (!ValidEvenAddress(mar.value)) return FALSE;
    } else if (align == ODD) {
        if (!ValidOddAddress(mar.value)) return FALSE;
    } else /* align == ANY */ {
        if (!ValidAddress(mar.value)) return FALSE;
    }
    SetTrigger(GR_50_TRIGGER, ((mar.value / 100) >= 50));
    SetMBR(((memory[mar.value & 0xFFFFFFFE] & FLAG_MASK) | ((value >> 8) & DIGIT_MASK)),
           ((memory[mar.value | 0x00000001] & FLAG_MASK) | (value & DIGIT_MASK)));
    SetMDR((mbr.digitOdd.flag ? FLAG_MASK : 0) | mbr.digitOdd.value);
    memory[mar.value & 0xFFFFFFFE] = (mbr.digitEven.flag << 4) | (mbr.digitEven.bit8 << 3) | (mbr.digitEven.bit4 << 2) |
                                     (mbr.digitEven.bit2 << 1) | mbr.digitEven.bit1;
    memory[mar.value | 0x00000001] = (mbr.digitOdd.flag << 4) | (mbr.digitOdd.bit8 << 3) | (mbr.digitOdd.bit4 << 2) |
                                     (mbr.digitOdd.bit2 << 1) | mbr.digitOdd.bit1;
    return TRUE;
}

static inline void ClearTriggers(void) {
    (void)memset((void *)triggers, OFF, sizeof(triggers));
    SetTrigger(I_TIME_TRIGGER, ON);
    SetTrigger(INCR_TRIGGER, ON);
}

static inline void SetTrigger(int trig, bool offOn) {
    triggers[trig] = offOn;
    if (offOn) cycleTriggers[trig] = ON;
}

static inline bool TestTrigger(int trig) {
    return triggers[trig];
}

static inline bool TestCycleTrigger(int trig) {
    return cycleTriggers[trig];
}

static bool TestBranch(int bc) {

    switch (bc) {

        case PROGRAM_SWITCH_1_INDICATOR:
            if (TestSwitch(PROGRAM_1_SWITCH)) return TRUE;
            break;

        case PROGRAM_SWITCH_2_INDICATOR:
            if (TestSwitch(PROGRAM_2_SWITCH)) return TRUE;
            break;

        case PROGRAM_SWITCH_3_INDICATOR:
            if (TestSwitch(PROGRAM_3_SWITCH)) return TRUE;
            break;

        case PROGRAM_SWITCH_4_INDICATOR:
            if (TestSwitch(PROGRAM_4_SWITCH)) return TRUE;
            break;

        case READ_CHECK_INDICATOR:
            if (TestTrigger(RD_CHK_TRIGGER)) {
                SetTrigger(RD_CHK_TRIGGER, OFF);
                return TRUE;
            }
            break;

        case WRITE_CHECK_INDICATOR:
            if (TestTrigger(WR_CHK_TRIGGER)) {
                SetTrigger(WR_CHK_TRIGGER, OFF);
                return TRUE;
            }
            break;

        case MAR_CHECK_INDICATOR:
            if (TestTrigger(MAR_CHK_TRIGGER)) return TRUE;
            break;

        case LAST_CARD_INDICATOR:
            if (TestTrigger(LAST_CARD_TRIGGER)) {
                SetTrigger(LAST_CARD_TRIGGER, OFF);
                SetLight(LAST_CARD_LIGHT, OFF);
                return TRUE;
            }
            break;

        case HIGH_POSITIVE_INDICATOR:
            if (TestTrigger(HP_TRIGGER)) return TRUE;
            break;

        case EQUAL_ZERO_INDICATOR:
            if (TestTrigger(EZ_TRIGGER)) return TRUE;
            break;

        case HP_OR_EQ_INDICATOR:
            if (TestTrigger(HP_TRIGGER) || TestTrigger(EZ_TRIGGER)) return TRUE;
            break;

        case ARITHMETIC_OVERFLOW_INDICATOR:
            if (TestTrigger(ARITH_CHK_TRIGGER)) {
                SetTrigger(ARITH_CHK_TRIGGER, OFF);
                return TRUE;
            }
            break;

        case EXPONENT_INDICATOR:
            if (TestTrigger(EXP_CHK_TRIGGER)) {
                SetTrigger(EXP_CHK_TRIGGER, OFF);
                return TRUE;
            }
            break;

        case MBR_EVEN_CHECK_INDICATOR:
            // Memory parity errors are not simulated
            break;

        case MBR_ODD_CHECK_INDICATOR:
            // Memory parity errors are not simulated
            break;

        case ANY_DATA_INDICATOR:
            if (TestTrigger(RD_CHK_TRIGGER)  || TestTrigger(WR_CHK_TRIGGER)) return TRUE;
            break;

        default:
            (void)printf("Undefined branch id: %d\n", bc);
            runState = CHECK_STOP_STATE;
    }

    return FALSE;
}

static inline void ClearRegisters(void) {
    ClearMAR();
    ClearMARs();
    ClearMBR();
    ClearMDR();
    ClearOpR();
    ClearDR();
    ClearMQR();
    ClearSABR();
    if (cpuModel == 2) {
        M2ClearReg(&xbr);
        M2ClearXR();
    }
}

static inline void ClearMAR(void) {
    (void)memcpy((void *)&mar, (void *)&initMAR, sizeof(struct maRegister));
}

static inline void CopyMAR(int dst, int src) {
    (void)memcpy((void *)&mars[dst], (void *)&mars[src], sizeof(struct maRegister));
}

static inline void SetMAR(int marsId, int value) {
    if (marsId == MAR_MAR) {
        SetDigit(&mar.digit10000, value / 10000 % 10);
        SetDigit(&mar.digit01000, value / 1000 % 10);
        SetDigit(&mar.digit00100, value / 100 % 10);
        SetDigit(&mar.digit00010, value / 10 % 10);
        SetDigit(&mar.digit00001, value % 10);
        mar.value = value;
    } else {
        SetDigit(&mars[marsId].digit10000, value / 10000 % 10);
        SetDigit(&mars[marsId].digit01000, value / 1000 % 10);
        SetDigit(&mars[marsId].digit00100, value / 100 % 10);
        SetDigit(&mars[marsId].digit00010, value / 10 % 10);
        SetDigit(&mars[marsId].digit00001, value % 10);
        mars[marsId].value = value;
    }
}

static inline void LoadMAR(int marsId) {
    if (marsId != MAR_MAR) {
        (void)memcpy((void *)&mar, (void *)&mars[marsId], sizeof(struct maRegister));
    }
}

static inline void IncrementMAR(int marsId, int inc) {
    int value;

    if (inc == 1) {
        SetTrigger(INCR_TRIGGER, ON);
        SetTrigger(DECR_TRIGGER, OFF);
        SetTrigger(PLUS_2_TRIGGER, OFF);
        SetTrigger(BYPASS_TRIGGER, OFF);
    } else if (inc == 2) {
        SetTrigger(INCR_TRIGGER, ON);
        SetTrigger(DECR_TRIGGER, OFF);
        SetTrigger(PLUS_2_TRIGGER, ON);
        SetTrigger(BYPASS_TRIGGER, OFF);
    } else if (inc < 0) {
        SetTrigger(INCR_TRIGGER, OFF);
        SetTrigger(DECR_TRIGGER, ON);
        SetTrigger(PLUS_2_TRIGGER, OFF);
        SetTrigger(BYPASS_TRIGGER, OFF);
    }

    if (marsId == MAR_MAR) {
        if (mar.value >= 0) {
            value = mar.value + inc;
            if (value < 0) value += MEMORY_SIZE;
            else if (value >= MEMORY_SIZE) value -= MEMORY_SIZE;
            SetMAR(marsId, value);
        } else {
            runState = CHECK_STOP_STATE;
        }
    } else {
        if (mars[marsId].value >= 0) {
            value = mars[marsId].value + inc;
            if (value < 0) value += MEMORY_SIZE;
            else if (value >= MEMORY_SIZE) value -= MEMORY_SIZE;
            SetMAR(marsId, value);
        } else {
            runState = CHECK_STOP_STATE;
        }
    }
}

static inline void SaveMAR(int marsId) {
    if (marsId != MAR_MAR) {
        (void)memcpy((void *)&mars[marsId], (void *)&mar, sizeof(struct maRegister));
        SetTrigger(BYPASS_TRIGGER, ON);
    }
}

static inline void ClearMARs(void) {
    (void)memcpy((void *)&mars, (void *)&initMARs, NUM_MARS * sizeof(struct maRegister));
}

static inline void ClearSingleMAR(int marsId) {
    if (marsId == MAR_MAR) {
        (void)memcpy((void *)&mar, (void *)&initMAR, sizeof(struct maRegister));
    } else {
        (void)memcpy((void *)&mars[marsId], (void *)&initMAR, sizeof(struct maRegister));
    }
}

static inline void ClearMBR(void) {
    (void)memcpy((void *)&mbr, (void *)&initMBR, sizeof(struct mbRegister));
}

static inline void ClearMDR(void) {
    (void)memcpy((void *)&mdr, (void *)&initMDR, sizeof(struct mdRegister));
}

static inline void ClearDR(void) {
    (void)memcpy((void *)&dr, (void *)&initDR, sizeof(struct dRegister));
}

static inline void ClearOpR(void) {
    (void)memcpy((void *)&opr, (void *)&initOpR, sizeof(struct opRegister));
}

static inline void ClearMQR(void) {
    (void)memcpy((void *)&mqr, (void *)&initMQR, sizeof(struct mqRegister));
}

static inline void ClearSABR(void) {
    (void)memcpy((void *)&sabr, (void *)&initSABR, sizeof(struct sabRegister));
}

static inline void SetDigit(volatile struct digit *d, int value) {
    d->check = parity[value & FLAG_DIGIT_MASK];
    d->flag = (value & FLAG_MASK) >> 4;
    d->bit8 = (value & 0x8) >> 3;
    d->bit4 = (value & 0x4) >> 2;
    d->bit2 = (value & 0x2) >> 1;
    d->bit1 = (value & 0x1);
    d->value = value & DIGIT_MASK;
}

static inline void CopyDigit(volatile struct digit *dst, volatile struct digit *src) {
    (void)memcpy((void *)dst, (void *)src, sizeof(struct digit));
}

static inline void SetMBR(int valueEven, int valueOdd) {
    SetDigit(&mbr.digitEven, valueEven);
    SetDigit(&mbr.digitOdd, valueOdd);
    if ((mbr.digitEven.value <= 9) && (mbr.digitOdd.value <= 9)) {
        mbr.value = 10 * mbr.digitEven.value + mbr.digitOdd.value;
    } else {
        mbr.value = -1;
    }
}

static inline void SetMDR(int value) {
    SetDigit(&mdr.digit, value);
    if (mdr.digit.value <= 9) {
        mdr.value = mdr.digit.value;
    } else {
        mdr.value = -1;
    }
}

static inline void SetDR(int value10, int value01) {
    SetDigit(&dr.digit10, value10 & DIGIT_MASK);
    SetDigit(&dr.digit01, value01 & DIGIT_MASK);
    if ((dr.digit10.value <= 9) && (dr.digit01.value <= 9)) {
        dr.value = 10 * dr.digit10.value + dr.digit01.value;
    } else {
        dr.value = -1;
    }
}

static inline void SetOpR(int value10, int value01) {
    SetDigit(&opr.digit10, value10 & DIGIT_MASK);
    SetDigit(&opr.digit01, value01 & DIGIT_MASK);
    if ((opr.digit10.value <= 9) && (opr.digit01.value <= 9)) {
        opr.value = 10 * opr.digit10.value + opr.digit01.value;
    } else {
        opr.value = -1;
    }
}

static inline void SetMQR(int value) {
    SetDigit(&mqr.digit, value & DIGIT_MASK);
    if (mqr.digit.value <= 9) {
        mqr.value = mqr.digit.value;
    } else {
        mqr.value = -1;
    }
}

static inline void SetSABR(int value10, int value01) {
    SetDigit(&sabr.digit10, value10 & DIGIT_MASK);
    SetDigit(&sabr.digit01, value01 & DIGIT_MASK);
    if ((sabr.digit10.value <= 9) && (sabr.digit01.value <= 9)) {
        sabr.value = 10 * sabr.digit10.value + sabr.digit01.value;
    } else {
        sabr.value = -1;
    }
}

static inline void SetMDRFlag(bool flag) {
    mdr.digit.check = parity[mdr.digit.value | (flag << 4)];
    mdr.digit.flag = flag;
}

static inline void TimeLog(char *msg) {
    if (timestampOpt) {
        time_t t = time(NULL);
        (void)printf("==> %s @ %s", msg, ctime(&t));
    }
}


// =================================  Model 2  =================================
//
// The Model 2 is implemented at the memory cycle level (10 usec) following the IBM 1620 Model 2 Intermediate Level
// Diagrams (227-5857-0, the "ILD"), the Model 2 reference manual (A26-5781-2), the Binary Capabilities and Index
// Registers manual (A26-5764-0), and the gate-level retro-1620 Model 2 emulator by Paul Kimpel, whose structure
// (one function per sub-operation state) is followed closely here.
//
// Model 2 memory cycles always access an even/odd pair of digits.  A fetch places the pair in MBR, a store writes
// one digit (or the pair) back through the memory inhibit register (MIR, not displayed -- the stored digit is shown
// in MDR).  Addition is done by the hardware adder (no add table in core), multiplication still uses the multiply
// table at 00100-00299.
//
// Digits are passed around as F8421 values (flag bit = FLAG_MASK).  The digit register (DR) holds two digits without
// flags, the flags being kept in the FL-1 (units) and FL-2 (tens) triggers.

// Model 2 data
static const struct opAttribute *op2 = &opAttributes[0];    // attributes of the current op code
static bool op2Indexable = FALSE;                                   // current P or Q address can be indexed
static int io2Variant = 0;                                          // I/O function variant (Q11 digit)

// ---------------------------------  Model 2 utilities  ---------------------------------

// True/complement (COMP gate is the inverse of the T/C trigger)
static inline bool M2Comp(void) {
    return !TestTrigger(TC_1_TRIGGER);
}

static inline void M2SetComp(bool offOn) {
    SetTrigger(TC_1_TRIGGER, !offOn);
}

static inline void M2FlipComp(void) {
    SetTrigger(TC_1_TRIGGER, !TestTrigger(TC_1_TRIGGER));
}

static inline void M2FlipTrigger(int trig) {
    SetTrigger(trig, !TestTrigger(trig));
}

// Five digit register access (pos 0 = units ... 4 = ten-thousands)
static volatile struct digit *M2RegDigit(volatile struct maRegister *r, int pos) {
    switch (pos) {
        case 4:  return &r->digit10000;
        case 3:  return &r->digit01000;
        case 2:  return &r->digit00100;
        case 1:  return &r->digit00010;
        default: return &r->digit00001;
    }
}

static void M2UpdateRegValue(volatile struct maRegister *r) {
    if ((r->digit10000.value <= 9) && (r->digit01000.value <= 9) && (r->digit00100.value <= 9) &&
        (r->digit00010.value <= 9) && (r->digit00001.value <= 9)) {
        r->value = 10000 * r->digit10000.value + 1000 * r->digit01000.value + 100 * r->digit00100.value +
                      10 * r->digit00010.value +        r->digit00001.value;
    } else {
        r->value = -1;
    }
}

static inline int M2GetRegDigit(volatile struct maRegister *r, int pos) {
    volatile struct digit *d = M2RegDigit(r, pos);
    return (d->flag << 4) | d->value;
}

static inline void M2SetRegDigit(volatile struct maRegister *r, int pos, int digit) {
    SetDigit(M2RegDigit(r, pos), digit & FLAG_DIGIT_MASK);
    M2UpdateRegValue(r);
}

static inline void M2ClearReg(volatile struct maRegister *r) {
    (void)memcpy((void *)r, (void *)&initMAR, sizeof(struct maRegister));
}

static inline void M2CopyReg(volatile struct maRegister *dst, volatile struct maRegister *src) {
    (void)memcpy((void *)dst, (void *)src, sizeof(struct maRegister));
}

// Copy a register, dropping flags (MARS registers and MAR do not hold flags)
static void M2CopyRegNoFlags(volatile struct maRegister *dst, volatile struct maRegister *src) {
    for (int pos = 0; pos < 5; ++pos) {
        SetDigit(M2RegDigit(dst, pos), M2RegDigit(src, pos)->value);
    }
    M2UpdateRegValue(dst);
}

static void M2SetRegValue(volatile struct maRegister *r, int value) {
    SetDigit(&r->digit10000, value / 10000 % 10);
    SetDigit(&r->digit01000, value / 1000 % 10);
    SetDigit(&r->digit00100, value / 100 % 10);
    SetDigit(&r->digit00010, value / 10 % 10);
    SetDigit(&r->digit00001, value % 10);
    r->value = value;
}

// Increment/decrement an address register by 1-9, modulo the memory size.  The five digit BCD counter drops any
// carry/borrow out of the high-order digit.
static void M2IncrReg(volatile struct maRegister *r, int inc) {
    if (r->value < 0) {
        SetTrigger(MAR_CHK_TRIGGER, ON);
        return;
    }
    int value = (r->value + inc) % 100000;
    if (value >= MEMORY_SIZE) value %= MEMORY_SIZE;
    M2SetRegValue(r, value);
}

static void M2DecrReg(volatile struct maRegister *r, int dec) {
    if (r->value < 0) {
        SetTrigger(MAR_CHK_TRIGGER, ON);
        return;
    }
    int value = r->value - dec;
    if (value < 0) value += 100000;
    if (value >= MEMORY_SIZE) value = MEMORY_SIZE - (100000 - value) % MEMORY_SIZE;
    M2SetRegValue(r, value);
}

// Index register select (X-4, X-2, X-1)
static inline void M2ClearXR(void) {
    (void)memcpy((void *)&xr, (void *)&initMQR, sizeof(struct mqRegister));
}

static inline void M2AddXR(int bits) {
    SetDigit(&xr.digit, (xr.digit.value + bits) & DIGIT_MASK);
    xr.value = xr.digit.value;
}

// Set MAR to the units digit address of the selected index register
static inline void M2SetIndexMAR(void) {
    M2SetRegValue(&mar, (TestTrigger(IX_BAND_2_TRIGGER) ? IX_BAND_2_OFFSET : 0) + IX_LENGTH * xr.digit.value + IX_BAND_1_UNITS);
}

// Multiplier/quotient register
static inline void M2IncrMQ(void) {
    SetMQR(mqr.digit.value + 1);
}

// Memory: fetch the digit pair addressed by MAR into MBR
static bool M2Fetch(void) {
    if (!ValidAddress(mar.value)) return FALSE;
    SetTrigger(GR_50_TRIGGER, ((mar.value / 100) >= 50));
    SetMBR(memory[mar.value & 0xFFFFFFFE], memory[mar.value | 0x00000001]);
    return TRUE;
}

static inline bool M2MAREven(void) {
    return !(mar.value & 0x1);
}

// MBR digit (F8421): even = TRUE for the even (high-order) digit of the pair
static inline int M2MBRDigit(bool even) {
    if (even) return (mbr.digitEven.flag << 4) | mbr.digitEven.value;
    return (mbr.digitOdd.flag << 4) | mbr.digitOdd.value;
}

// MBR digit at the MAR address
static inline int M2MARDigit(void) {
    return M2MBRDigit(M2MAREven());
}

// Memory: store one digit (F8421) at the MAR address, the other digit of the pair is unchanged
static bool M2Store(int digit) {
    if (!ValidAddress(mar.value)) return FALSE;
    memory[mar.value] = digit & FLAG_DIGIT_MASK;
    SetMDR(digit & FLAG_DIGIT_MASK);
    return TRUE;
}

// Memory: store one digit at the MAR address, keeping the flag already in memory
static bool M2StoreNoFlag(int digit) {
    if (!ValidAddress(mar.value)) return FALSE;
    return M2Store((memory[mar.value] & FLAG_MASK) | (digit & DIGIT_MASK));
}

// Memory: store a digit pair (F8421) in the pair addressed by MAR
static bool M2StorePair(int even, int odd) {
    if (!ValidAddress(mar.value)) return FALSE;
    memory[mar.value & 0xFFFFFFFE] = even & FLAG_DIGIT_MASK;
    memory[mar.value | 0x00000001] = odd & FLAG_DIGIT_MASK;
    SetMDR(memory[mar.value]);
    return TRUE;
}

// Memory: store a digit pair, keeping the flags already in memory
static bool M2StorePairNoFlags(int even, int odd) {
    if (!ValidAddress(mar.value)) return FALSE;
    return M2StorePair((memory[mar.value & 0xFFFFFFFE] & FLAG_MASK) | (even & DIGIT_MASK),
                       (memory[mar.value | 0x00000001] & FLAG_MASK) | (odd & DIGIT_MASK));
}

// Digit register (DR), with flags kept in FL-2 (tens) and FL-1 (units)
static inline void M2UpdateDRValue(void) {
    if ((dr.digit10.value <= 9) && (dr.digit01.value <= 9)) {
        dr.value = 10 * dr.digit10.value + dr.digit01.value;
    } else {
        dr.value = -1;
    }
}

static inline int M2GetDREven(void) {
    return (TestTrigger(FL_2_TRIGGER) ? FLAG_MASK : 0) | dr.digit10.value;
}

static inline int M2GetDROdd(void) {
    return (TestTrigger(FL_1_TRIGGER) ? FLAG_MASK : 0) | dr.digit01.value;
}

static inline void M2SetDREven(int digit) {
    SetDigit(&dr.digit10, digit & DIGIT_MASK);
    M2UpdateDRValue();
    SetTrigger(FL_2_TRIGGER, (digit & FLAG_MASK) != 0);
}

static inline void M2SetDROdd(int digit) {
    SetDigit(&dr.digit01, digit & DIGIT_MASK);
    M2UpdateDRValue();
    SetTrigger(FL_1_TRIGGER, (digit & FLAG_MASK) != 0);
}

static inline void M2ResetDREven(void) {
    SetTrigger(FL_2_TRIGGER, OFF);
}

static inline void M2ResetDROdd(void) {
    SetTrigger(FL_1_TRIGGER, OFF);
}

// Set both DR digits without changing FL-1/FL-2
static inline void M2SetDRDigits(int value10, int value01) {
    SetDigit(&dr.digit10, value10 & DIGIT_MASK);
    SetDigit(&dr.digit01, value01 & DIGIT_MASK);
    M2UpdateDRValue();
}

// Shift DR tens to DR units (FL-2 to FL-1), returns the new units digit with its flag
static int M2ShiftDREvenOdd(void) {
    int digit = M2GetDREven();
    SetDigit(&dr.digit01, digit & DIGIT_MASK);
    M2UpdateDRValue();
    SetTrigger(FL_1_TRIGGER, TestTrigger(FL_2_TRIGGER));
    M2ResetDREven();
    return digit;
}

// Adder:  add the P digit (addend) to the Q digit in DR units, leaving the sum in DR units (FL-1 unchanged).  The
// P digit is complemented by P COMP, the Q digit by COMP, CARRY IN is included and CARRY OUT is set.
static int M2AddDigits(int addend) {
    int p = addend & FLAG_DIGIT_MASK;
    int q = dr.digit01.value & DIGIT_MASK;
    int pIndex = pCompTable[TestTrigger(P_COMP_TRIGGER) ? 1 : 0][(parity[p] << 5) | p];
    int qIndex = qCompTable[M2Comp() ? 1 : 0][TestTrigger(CARRY_IN_TRIGGER) ? 1 : 0][(parity[q] << 5) | q];
    int sum = addTable[pIndex][qIndex & 0x1F];

    SetTrigger(CARRY_OUT_TRIGGER, ((sum & 0x40) != 0) || ((qIndex & 0x20) != 0));
    SetDigit(&dr.digit01, sum & DIGIT_MASK);
    M2UpdateDRValue();
    return sum & DIGIT_MASK;
}

// Model 2 panic (internal error)
static void M2Panic(char *msg) {
    (void)printf("Model 2 internal error: %s (op %d, cycle %d)\n", msg, opCode, cycle);
    runState = CHECK_STOP_STATE;
}

// Indicator test for Branch Indicator / Branch No Indicator (A26-5781-2 Table 4, A26-5764-0 Table 2)
static bool M2TestIndicator(int code) {
    bool isSet = FALSE;

    switch (code) {
        case PROGRAM_SWITCH_1_INDICATOR:  isSet = TestSwitch(PROGRAM_1_SWITCH);  break;
        case PROGRAM_SWITCH_2_INDICATOR:  isSet = TestSwitch(PROGRAM_2_SWITCH);  break;
        case PROGRAM_SWITCH_3_INDICATOR:  isSet = TestSwitch(PROGRAM_3_SWITCH);  break;
        case PROGRAM_SWITCH_4_INDICATOR:  isSet = TestSwitch(PROGRAM_4_SWITCH);  break;

        case READ_CHECK_INDICATOR:
            isSet = TestTrigger(RD_CHK_TRIGGER);
            SetTrigger(RD_CHK_TRIGGER, OFF);
            break;

        case WRITE_CHECK_INDICATOR:
            isSet = TestTrigger(WR_CHK_TRIGGER);
            SetTrigger(WR_CHK_TRIGGER, OFF);
            break;

        case LAST_CARD_INDICATOR:
            isSet = TestTrigger(LAST_CARD_TRIGGER);
            SetTrigger(LAST_CARD_TRIGGER, OFF);
            SetLight(LAST_CARD_LIGHT, OFF);
            break;

        case HIGH_POSITIVE_INDICATOR:  isSet = TestTrigger(HP_TRIGGER);  break;
        case EQUAL_ZERO_INDICATOR:     isSet = TestTrigger(EZ_TRIGGER);  break;
        case HP_OR_EQ_INDICATOR:       isSet = TestTrigger(HP_TRIGGER) || TestTrigger(EZ_TRIGGER);  break;

        case ARITHMETIC_OVERFLOW_INDICATOR:
            isSet = TestTrigger(ARITH_CHK_TRIGGER);
            SetTrigger(ARITH_CHK_TRIGGER, OFF);
            break;

        case EXPONENT_INDICATOR:
            isSet = TestTrigger(EXP_CHK_TRIGGER);
            SetTrigger(EXP_CHK_TRIGGER, OFF);
            break;

        case MBR_EVEN_CHECK_INDICATOR:
            isSet = TestTrigger(MBR_E_CHK_TRIGGER);
            SetTrigger(MBR_E_CHK_TRIGGER, OFF);
            break;

        case MBR_ODD_CHECK_INDICATOR:
            // Memory parity errors are not simulated
            break;

        case ANY_DATA_INDICATOR:
            isSet = TestTrigger(RD_CHK_TRIGGER) || TestTrigger(WR_CHK_TRIGGER) || TestTrigger(MBR_E_CHK_TRIGGER);
            break;

        case IX_BAND_0_INDICATOR:  isSet = !TestTrigger(IX_BAND_1_TRIGGER) && !TestTrigger(IX_BAND_2_TRIGGER);  break;
        case IX_BAND_1_INDICATOR:  isSet = TestTrigger(IX_BAND_1_TRIGGER);  break;
        case IX_BAND_2_INDICATOR:  isSet = TestTrigger(IX_BAND_2_TRIGGER);  break;

        default:
            // MAR check (08), 1443 (25, 33-35) and 1311 (36-39) indicators, undefined codes
            break;
    }

    return isSet;
}

// ---------------------------------  Model 2 I-cycle control  ---------------------------------

// Reset the instruction state at the start of the I-cycles
static void M2ResetICycle(void) {
    SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
    SetTrigger(FIRST_CYCLE_DLYD_TRIGGER, OFF);
    SetTrigger(MULTIPLY_UNITS_TRIGGER, OFF);
    SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    SetTrigger(ADD_ENT_TRIGGER, OFF);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(CARRY_IN_TRIGGER, OFF);
    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    M2SetComp(OFF);
    SetTrigger(DIV_1_CYCLE_TRIGGER, OFF);
    SetTrigger(DIV_LAST_CYC_TRIGGER, OFF);
    SetTrigger(DIV_SIGN_TRIGGER, OFF);
    SetTrigger(EXMIT_ENT_TRIGGER, OFF);
    SetTrigger(EXMIT_MODE_TRIGGER, OFF);
    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
    SetTrigger(IX_EXEC_TRIGGER, OFF);
    SetTrigger(LAST_LD_CYC_TRIGGER, OFF);
    SetTrigger(MC_1_TRIGGER, OFF);
    SetTrigger(MC_2_TRIGGER, OFF);
    SetTrigger(P_COMP_TRIGGER, OFF);
    SetTrigger(RE_COMP_TRIGGER, OFF);
    SetTrigger(REC_MARK_TRIGGER, OFF);
    SetTrigger(X_SIG_DIGIT_TRIGGER, OFF);
    M2ResetDREven();
    M2ResetDROdd();

    // Floating point
    SetTrigger(CNTR_COMP_TRIGGER, OFF);
    SetTrigger(DIGIT_FORCE_ENTRY_TRIGGER, OFF);
    SetTrigger(DIG_FORCE_MODE_TRIGGER, OFF);
    SetTrigger(D_GT_99_TRIGGER, OFF);
    SetTrigger(EXP_ADD_TRIGGER, OFF);
    SetTrigger(EXP_MODIFY_TRIGGER, OFF);
    SetTrigger(EXP_MOD_ENTRY_TRIGGER, OFF);
    SetTrigger(EXP_MODIFY_REQD_TRIGGER, OFF);
    SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
    SetTrigger(OFLO_CORR_TRIGGER, OFF);
    SetTrigger(UNFLO_ZERO_TRIGGER, OFF);
    SetTrigger(EXP_XMIT_TRIGGER, OFF);
    SetTrigger(EXTRA_SFT_CYC_TRIGGER, OFF);
    SetTrigger(FALSE_XMIT_TRIGGER, OFF);
    SetTrigger(FALSE_XMIT_ENTRY_TRIGGER, OFF);
    SetTrigger(FDIV_TRIGGER, OFF);
    SetTrigger(FDIV_ENTRY_TRIGGER, OFF);
    SetTrigger(FMUL_ENTRY_TRIGGER, OFF);
    SetTrigger(FMUL_MODE_TRIGGER, OFF);
    SetTrigger(FORCE_FLAG_1_TRIGGER, OFF);
    SetTrigger(HP_AUX_TRIGGER, OFF);
    SetTrigger(FRAC_ADD_ENTRY_TRIGGER, OFF);
    SetTrigger(FRAC_ADD_MODE_TRIGGER, OFF);
    SetTrigger(FRAC_COMPARE_MODE_TRIGGER, OFF);
    SetTrigger(FRAC_COMPR_ENTRY_TRIGGER, OFF);
    SetTrigger(HI_ORDER_ZERO_TRIGGER, OFF);
    SetTrigger(LD_TRIGGER, OFF);
    SetTrigger(LD_ENTRY_TRIGGER, OFF);
    SetTrigger(NORM_SHIFT_R_TRIGGER, OFF);
    SetTrigger(SCAN_Q_EXIT_TRIGGER, OFF);
    SetTrigger(RESULT_XMIT_TRIGGER, OFF);
    SetTrigger(SCAN_ENTRY_TRIGGER, OFF);
    SetTrigger(SCAN_MINUS_TRIGGER, OFF);
    SetTrigger(SCAN_MODE_TRIGGER, OFF);
    SetTrigger(SCAN_Q_TRIGGER, OFF);
    SetTrigger(SHIFT_ENTRY_TRIGGER, OFF);
    SetTrigger(SHIFT_MODE_TRIGGER, OFF);
    SetTrigger(SIG_DIGIT_TRIGGER, OFF);

    ClearMQR();
}

// I-cycle entry:  end the current instruction and start the next one at I-1
static void M2EnterICycle(void) {
    SetTrigger(I_CYCLE_ENTRY_TRIGGER, ON);
    SetTrigger(I_TIME_TRIGGER, ON);
    SetTrigger(E_TIME_TRIGGER, OFF);
    if (TestTrigger(EZ_TRIGGER)) {
        SetTrigger(HP_TRIGGER, OFF);
    }
    if (TestTrigger(OFLO_UNFLO_TRIGGER) || TestTrigger(UNFLO_ZERO_TRIGGER)) {
        SetTrigger(EXP_CHK_TRIGGER, ON);
    }
    M2ResetICycle();
    cycle = FIRST_CYCLE_MODEL_2;
}

// Indexing entry
static void M2EnterIndexing(void) {
    SetTrigger(IX_ENT_TRIGGER, ON);
    SetTrigger(IA_ENT_TRIGGER, OFF);
    M2ClearReg(&mars[PR2_MAR]);
    ClearMQR();
    if (TestTrigger(P_Q_TRIGGER)) {
        M2ClearReg(&mars[OR2_MAR]);
        M2ClearReg(&mars[OR3_MAR]);
    } else {
        M2ClearReg(&mars[OR1_MAR]);
    }
    M2SetIndexMAR();
    cycle = IX_CYCLE_MODEL_2;
}

// Indirect addressing entry
static void M2EnterIndirecting(void) {
    SetTrigger(IA_ENT_TRIGGER, ON);
    cycle = IA1_CYCLE_MODEL_2;
}

// Continue P or Q address formation:  indexing takes precedence over indirect addressing
static void M2ContinueAddressing(void) {
    if ((xr.digit.value != 0) && (TestTrigger(P_Q_TRIGGER) || !op2->indexOp)) {
        M2EnterIndexing();
    } else if (TestTrigger(IA_TRIGGER)) {
        M2EnterIndirecting();
    } else {
        M2ExitAddressing();
    }
}

// Begin an input/output or control operation (all I/O is performed in E-2)
static void M2BeginIO(void) {
    int device = dr.value;

    SetTrigger(MEM_OFLOW_TRIGGER, OFF);
    SetTrigger(STOP_TRIGGER, OFF);
    SetTrigger(DISCN_GATE_TRIGGER, OFF);
    SetTrigger(RSP_GATE_TRIGGER, OFF);
    SetTrigger(RW_CALL_TRIGGER, ON);
    SetTrigger(IO_FLAG_TRIGGER, OFF);
    SetTrigger(IO_SYNC_TRIGGER, OFF);

    if (device == 1) {
        if (opCode == K_OPCODE) {
            if (io2Variant == 1) {
                BeginIOInstruction(SPTY_IO);
            } else if (io2Variant == 2) {
                BeginIOInstruction(RCTY_IO);
            } else if (io2Variant == 8) {
                BeginIOInstruction(TBTY_IO);
            } else {
                (void)printf("Undefined control code: %d\n", io2Variant);
                runState = CHECK_STOP_STATE;
                return;
            }
            SetTrigger(IO_HOLD_TRIGGER, ON);
        } else if (opCode == DN_OPCODE) {
            BeginIOInstruction(DNTY_IO);
        } else if (opCode == RN_OPCODE) {
            BeginIOInstruction(RNTY_IO);
            SetTrigger(IO_HOLD_TRIGGER, ON);
        } else if (opCode == RA_OPCODE) {
            BeginIOInstruction(RATY_IO);
            SetTrigger(IO_HOLD_TRIGGER, ON);
        } else if (opCode == WN_OPCODE) {
            BeginIOInstruction(WNTY_IO);
        } else /* opCode == WA_OPCODE */ {
            BeginIOInstruction(WATY_IO);
        }

    } else if ((device == 4) && ((opCode == DN_OPCODE) || (opCode == WN_OPCODE) || (opCode == WA_OPCODE))) {
        if (opCode == DN_OPCODE) {
            BeginIOInstruction(DNCD_IO);
        } else if (opCode == WN_OPCODE) {
            BeginIOInstruction(WNCD_IO);
        } else {
            BeginIOInstruction(WACD_IO);
        }
        SetTrigger(PCH_FEED_TRIGGER, ON);
        if (!punchReady) SetLight(PUNCH_NO_FEED_LIGHT, ON);

    } else if ((device == 5) && ((opCode == RN_OPCODE) || (opCode == RA_OPCODE))) {
        BeginIOInstruction((opCode == RN_OPCODE) ? RNCD_IO : RACD_IO);
        SetTrigger(IO_HOLD_TRIGGER, ON);
        SetTrigger(RDR_FEED_TRIGGER, ON);
        if (!readerReady) SetLight(READER_NO_FEED_LIGHT, ON);

    } else {
        (void)printf("Unsupported I/O device or operation: device %d, op %d\n", device, opCode);
        runState = CHECK_STOP_STATE;
        return;
    }

    SetTrigger(I_TIME_TRIGGER, OFF);
    SetTrigger(E_TIME_TRIGGER, ON);
    cycle = E2_CYCLE_MODEL_2;
}

// End an input/output or control operation
static void M2ExitIO(void) {
    SetTrigger(MEM_OFLOW_TRIGGER, OFF);
    SetTrigger(DISCN_GATE_TRIGGER, OFF);
    SetTrigger(RSP_GATE_TRIGGER, OFF);
    SetTrigger(RW_CALL_TRIGGER, OFF);
    SetTrigger(IO_EXIT_TRIGGER, ON);
    SetTrigger(IO_FLAG_TRIGGER, OFF);
    SetTrigger(IO_SYNC_TRIGGER, OFF);
    M2EnterICycle();
}

// End of P or Q address formation
static void M2ExitAddressing(void) {
    if (TestTrigger(P_Q_TRIGGER)) {
        if (opCode == B_OPCODE) {             // Branch exits after the P address
            SetTrigger(BRCH_TRIGGER, ON);
            M2EnterICycle();
        } else {
            cycle = I5_CYCLE_MODEL_2;
        }
        return;
    }

    switch (opCode) {
        case K_OPCODE:
        case DN_OPCODE:
        case RN_OPCODE:
        case RA_OPCODE:
        case WN_OPCODE:
        case WA_OPCODE:
            M2BeginIO();
            break;

        case NOP_OPCODE:
        case BI_OPCODE:
        case BNI_OPCODE:
        case BS_OPCODE:
            M2EnterICycle();
            break;

        case H_OPCODE:
            M2EnterICycle();
            runState = STOPPED_STATE;
            TimeLog("Halt");
            break;

        default:
            M2EnterECycle();
            break;
    }
}

// ---------------------------------  Model 2 E-cycle control  ---------------------------------

// E-cycle entry
static void M2EnterECycle(void) {
    SetTrigger(E_CYCLE_ENTRY_TRIGGER, ON);
    SetTrigger(I_TIME_TRIGGER, OFF);
    SetTrigger(E_TIME_TRIGGER, ON);
    ClearMQR();

    if (!op2->valid) {
        if (opr.value >= 0) {
            (void)printf("Invalid opcode: %d\n", opr.value);
        } else {
            (void)printf("Invalid opcode: 0x%X%X\n", opr.digit10.value, opr.digit01.value);
        }
        SetTrigger(MAR_CHK_TRIGGER, ON);
        return;
    }

    switch (opCode) {
        case FADD_OPCODE:
        case FSUB_OPCODE:
        case FDIV_OPCODE:
            M2SetComp(ON);              // exponent compare/subtract
            // fall through
        case FMUL_OPCODE:
            SetTrigger(EXP_ADD_TRIGGER, ON);
            SetTrigger(ADD_ENT_TRIGGER, ON);
            break;

        case FSL_OPCODE:
            SetTrigger(SCAN_Q_TRIGGER, ON);
            M2EnterFPScan();
            break;

        case FSR_OPCODE:
            M2EnterFPShift();
            break;

        case TFL_OPCODE:
        case BTFL_OPCODE:
        case BTAM_OPCODE:
        case TDM_OPCODE:
        case TFM_OPCODE:
        case BTM_OPCODE:
        case BTA_OPCODE:
        case TD_OPCODE:
        case TF_OPCODE:
        case BT_OPCODE:
        case TRNM_OPCODE:
        case TR_OPCODE:
        case MA_OPCODE:
            SetTrigger(EXMIT_ENT_TRIGGER, ON);
            break;

        case SM_OPCODE:
        case CM_OPCODE:
        case S_OPCODE:
        case C_OPCODE:
            M2SetComp(ON);
            // fall through
        case AM_OPCODE:
        case A_OPCODE:
            SetTrigger(ADD_ENT_TRIGGER, ON);
            break;

        case MM_OPCODE:
        case M_OPCODE:
        case OTD_OPCODE:
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            SetTrigger(EZ_TRIGGER, ON);
            SetTrigger(HP_TRIGGER, ON);
            break;

        case LDM_OPCODE:
        case LD_OPCODE:
            SetTrigger(EXMIT_ENT_TRIGGER, ON);
            // fall through
        case TNS_OPCODE:
        case TNF_OPCODE:
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            break;

        case DM_OPCODE:
        case D_OPCODE:
        case DTO_OPCODE:
            SetTrigger(DIV_1_CYCLE_TRIGGER, ON);
            M2EnterAdd();               // add entry is not set for the first cycle
            M2SetComp(ON);
            break;

        case BX_OPCODE:
        case BXM_OPCODE:
        case BCX_OPCODE:
        case BCXM_OPCODE:
            SetTrigger(ADD_ENT_TRIGGER, ON);
            // fall through
        case BLX_OPCODE:
        case BLXM_OPCODE:
        case BSX_OPCODE:
            if ((opCode == BLX_OPCODE) || (opCode == BLXM_OPCODE) || (opCode == BSX_OPCODE)) {
                SetTrigger(EXMIT_ENT_TRIGGER, ON);
            }
            if (!TestTrigger(IX_BAND_1_TRIGGER) && !TestTrigger(IX_BAND_2_TRIGGER)) {
                (void)printf("Index register opcode with no band selected: %d\n", opCode);
                SetTrigger(MAR_CHK_TRIGGER, ON);
                return;
            }
            SetTrigger(IX_EXEC_TRIGGER, ON);
            break;

        case ORF_OPCODE:
        case ANDF_OPCODE:
        case CPFL_OPCODE:
        case EORF_OPCODE:
            SetTrigger(EZ_TRIGGER, ON);
            break;

        default:
            break;
    }

    if (op2->eCycle != 0) {
        cycle = op2->eCycle;
    } else {
        M2Panic("no E-cycles for op code");
    }
}

// Add entry (A, AM, S, SM, C, CM, FADD, FSUB, ...)
static void M2EnterAdd(void) {
    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
    SetTrigger(ADD_MODE_TRIGGER, ON);
    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
    if (!TestTrigger(EXP_MOD_ENTRY_TRIGGER) && !TestTrigger(FRAC_ADD_ENTRY_TRIGGER) &&
        !TestTrigger(FRAC_COMPR_ENTRY_TRIGGER) && !TestTrigger(FDIV_ENTRY_TRIGGER) &&
        !TestTrigger(SCAN_ENTRY_TRIGGER) && !TestTrigger(SHIFT_ENTRY_TRIGGER)) {
        SetTrigger(EZ_TRIGGER, ON);
        SetTrigger(HP_TRIGGER, ON);
    }
}

// Transmit entry (TF, TFM, TD, TDM, TR, TRNM, ...)
static void M2EnterTransmit(void) {
    SetTrigger(EXMIT_MODE_TRIGGER, ON);
    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
    SetTrigger(EXMIT_ENT_TRIGGER, OFF);
    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
    SetTrigger(RE_COMP_TRIGGER, OFF);
}

// Floating point mode change (ILD 10.00.93.1)
static void M2ChangeFPMode(void) {
    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
    M2SetComp(OFF);
    SetTrigger(P_COMP_TRIGGER, OFF);
    SetTrigger(RE_COMP_TRIGGER, OFF);
    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    if (!TestTrigger(SHIFT_ENTRY_TRIGGER) && !TestTrigger(SCAN_ENTRY_TRIGGER)) {
        SetTrigger(HP_TRIGGER, ON);
        SetTrigger(EZ_TRIGGER, ON);
    }
}

// Floating point scan entry (ILD 10.00.82.1)
static void M2EnterFPScan(void) {
    SetTrigger(SCAN_ENTRY_TRIGGER, ON);
    M2ChangeFPMode();
    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(SCAN_MODE_TRIGGER, ON);
    SetTrigger(EXP_ADD_TRIGGER, OFF);
    SetTrigger(EXP_XMIT_TRIGGER, OFF);
    SetTrigger(FRAC_ADD_MODE_TRIGGER, OFF);
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point shift entry (ILD 10.00.84.1)
static void M2EnterFPShift(void) {
    SetTrigger(SHIFT_ENTRY_TRIGGER, ON);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    M2ChangeFPMode();
    SetTrigger(SHIFT_MODE_TRIGGER, ON);
    SetTrigger(SCAN_MODE_TRIGGER, OFF);
    SetTrigger(SIG_DIGIT_TRIGGER, OFF);
    SetTrigger(EXP_MODIFY_TRIGGER, OFF);
    M2EnterTransmit();
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point fraction add entry (ILD 10.00.85.1)
static void M2EnterFPFractionAdd(void) {
    SetTrigger(FRAC_ADD_ENTRY_TRIGGER, ON);
    M2ChangeFPMode();
    SetTrigger(ADD_ENT_TRIGGER, ON);
    if (opCode == FSUB_OPCODE) {
        M2SetComp(ON);
    }
    SetTrigger(CARRY_IN_TRIGGER, M2Comp());
    SetTrigger(FRAC_ADD_MODE_TRIGGER, ON);
    SetTrigger(SCAN_MODE_TRIGGER, OFF);
    SetTrigger(EXMIT_MODE_TRIGGER, OFF);
    SetTrigger(EXP_ADD_TRIGGER, OFF);
    SetTrigger(SHIFT_MODE_TRIGGER, OFF);
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point fraction compare entry (ILD 10.00.90.1)
static void M2EnterFPFractionCompare(void) {
    SetTrigger(FRAC_COMPR_ENTRY_TRIGGER, ON);
    M2ChangeFPMode();
    SetTrigger(FRAC_COMPARE_MODE_TRIGGER, ON);
    SetTrigger(EXP_ADD_TRIGGER, OFF);
    M2SetComp(ON);
    SetTrigger(ADD_ENT_TRIGGER, ON);
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point multiply entry (ILD 10.00.89.1)
static void M2EnterFPMultiply(void) {
    SetTrigger(FMUL_ENTRY_TRIGGER, ON);
    M2ChangeFPMode();
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(EXP_ADD_TRIGGER, OFF);
    SetTrigger(FMUL_MODE_TRIGGER, ON);
    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
    cycle = E5_CYCLE_MODEL_2;
}

// Floating point load dividend entry (ILD 10.00.92.1)
static void M2EnterFPLD(void) {
    SetTrigger(LD_ENTRY_TRIGGER, ON);
    SetTrigger(EXMIT_MODE_TRIGGER, OFF);
    SetTrigger(LD_TRIGGER, ON);
    SetTrigger(FALSE_XMIT_TRIGGER, OFF);
    SetTrigger(EXMIT_ENT_TRIGGER, ON);
    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
    cycle = E5_CYCLE_MODEL_2;
}

// Floating point divide entry (ILD 10.00.92.1)
static void M2EnterFPDivide(void) {
    SetTrigger(FDIV_ENTRY_TRIGGER, ON);
    M2ChangeFPMode();
    SetTrigger(DIV_1_CYCLE_TRIGGER, ON);
    M2EnterAdd();                       // add entry is not set for the first cycle
    M2SetComp(ON);
    SetTrigger(FDIV_TRIGGER, ON);
    SetTrigger(LD_TRIGGER, OFF);
    SetTrigger(LAST_LD_CYC_TRIGGER, OFF);
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point exponent modify entry (ILD 10.00.86.1)
static void M2EnterFPExponentModify(void) {
    SetTrigger(EXP_MOD_ENTRY_TRIGGER, ON);
    if (TestTrigger(HP_TRIGGER)) {
        SetTrigger(HP_AUX_TRIGGER, ON);
    }
    SetTrigger(HP_TRIGGER, ON);
    SetTrigger(EXMIT_MODE_TRIGGER, OFF);
    SetTrigger(EXP_MODIFY_TRIGGER, ON);
    SetTrigger(SHIFT_MODE_TRIGGER, OFF);
    SetTrigger(FMUL_MODE_TRIGGER, OFF);
    SetTrigger(FRAC_ADD_MODE_TRIGGER, OFF);
    SetTrigger(FDIV_TRIGGER, OFF);
    if (TestTrigger(EXP_MODIFY_REQD_TRIGGER) && TestTrigger(OFLO_CORR_TRIGGER)) {
        SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
        SetTrigger(UNFLO_ZERO_TRIGGER, OFF);
    }
    SetTrigger(ADD_ENT_TRIGGER, ON);
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point exponent transmit entry (ILD 10.00.81.1)
static void M2EnterFPExponentTransmit(void) {
    SetTrigger(EXP_XMIT_TRIGGER, ON);
    SetTrigger(EXMIT_ENT_TRIGGER, ON);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(EXP_ADD_TRIGGER, OFF);
    M2ChangeFPMode();
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point false transmit entry (ILD 10.00.91.1)
static void M2EnterFPFalseTransmit(void) {
    SetTrigger(FALSE_XMIT_ENTRY_TRIGGER, ON);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(FALSE_XMIT_TRIGGER, ON);
    SetTrigger(FRAC_COMPARE_MODE_TRIGGER, OFF);
    M2EnterTransmit();
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point result (mantissa) transmit entry (ILD 10.00.83.1)
static void M2EnterFPResultTransmit(void) {
    SetTrigger(RESULT_XMIT_TRIGGER, ON);
    SetTrigger(EXMIT_ENT_TRIGGER, ON);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(SCAN_MODE_TRIGGER, OFF);
    SetTrigger(EXP_MODIFY_TRIGGER, OFF);
    cycle = E1_CYCLE_MODEL_2;
}

// Floating point digit force (store floating zero or infinity) entry (ILD 10.00.88.1)
static void M2EnterFPDigitForce(void) {
    SetTrigger(DIGIT_FORCE_ENTRY_TRIGGER, ON);
    ClearMQR();
    SetTrigger(FIRST_CYCLE_TRIGGER, ON);
    SetTrigger(EXMIT_ENT_TRIGGER, OFF);
    SetTrigger(FIELD_MK_1_TRIGGER, OFF);
    SetTrigger(FIELD_MK_2_TRIGGER, OFF);
    SetTrigger(ADD_MODE_TRIGGER, OFF);
    SetTrigger(FRAC_ADD_MODE_TRIGGER, OFF);
    SetTrigger(EXP_MODIFY_TRIGGER, OFF);
    SetTrigger(DIG_FORCE_MODE_TRIGGER, ON);
    cycle = E2_CYCLE_MODEL_2;           // no E-1 cycles
}

// Floating point exponent overflow/underflow check at the end of an exponent add/subtract (ILD 10.00.93.1)
static void M2CheckFPExponentOfloUflo(void) {
    if (TestTrigger(CARRY_OUT_TRIGGER) && !M2Comp()) {
        if (((opCode == FMUL_OPCODE) && TestTrigger(HP_TRIGGER)) ||
            ((opCode == FDIV_OPCODE) && !TestTrigger(HP_TRIGGER))) {
            if (TestTrigger(EZ_TRIGGER)) {
                SetTrigger(OFLO_CORR_TRIGGER, ON);
            }
        }
        if (TestTrigger(HP_TRIGGER)) {
            SetTrigger(OFLO_UNFLO_TRIGGER, ON);
        } else {
            SetTrigger(UNFLO_ZERO_TRIGGER, ON);
        }
    }
}

// ---------------------------------  Model 2 floating point sub-operations  ---------------------------------

// FSL scan:  scan Q via OR1 to the field mark, leaving PR1 at the high-order digit (ILD 10.00.82.1)
static void M2StepE1FPScan05(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SCAN_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    M2CopyReg(&mars[PR1_MAR], &mar);
    M2DecrReg(&mars[OR1_MAR], 1);
    if (M2MARDigit() & FLAG_MASK) {
        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
            SetTrigger(SCAN_MINUS_TRIGGER, ON);
        } else {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
    }
    cycle = E2_CYCLE_MODEL_2;
}

static void M2StepE2FPScan05(void) {
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (!M2Fetch()) return;
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        if (!M2Store(M2MARDigit() & DIGIT_MASK)) return;     // clear the old field mark
        SetTrigger(HI_ORDER_ZERO_TRIGGER, ON);
        M2EnterFPShift();
    } else {
        cycle = E1_CYCLE_MODEL_2;
    }
}

// Scan P:  scan P via PR1 to the field mark (ILD 10.00.82.1)
static void M2StepE1FPScanP(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SCAN_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (!M2Fetch()) return;
    M2DecrReg(&mars[PR1_MAR], 1);
    if (M2MARDigit() & FLAG_MASK) {
        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
            SetTrigger(SCAN_MINUS_TRIGGER, ON);
        } else {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Count CR1 (low-order two digits only) up or down per COUNTER COMP
static void M2CountCR1(void) {
    M2CopyReg(&mar, &mars[CR1_MAR]);
    if (TestTrigger(CNTR_COMP_TRIGGER)) {
        M2IncrReg(&mar, 1);
    } else {
        M2DecrReg(&mar, 1);
    }
    M2ClearReg(&mars[CR1_MAR]);
    M2SetRegDigit(&mars[CR1_MAR], 0, M2GetRegDigit(&mar, 0));
    M2SetRegDigit(&mars[CR1_MAR], 1, M2GetRegDigit(&mar, 1));
}

static void M2StepE2FPScanP(void) {
    SetTrigger(EZ_TRIGGER, OFF);
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        SetTrigger(EXMIT_ENT_TRIGGER, ON);
        M2EnterFPResultTransmit();      // P is insignificant, the result is Q
    } else {
        M2CountCR1();
        if ((mars[CR1_MAR].value == 0) && !TestTrigger(D_GT_99_TRIGGER)) {
            M2EnterFPShift();
        } else {
            cycle = E1_CYCLE_MODEL_2;
        }
    }
}

// Scan Q:  scan Q via OR1 to the field mark (ILD 10.00.82.1)
static void M2StepE1FPScanQ(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SCAN_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    M2DecrReg(&mars[OR1_MAR], 1);
    if (M2MARDigit() & FLAG_MASK) {
        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
            SetTrigger(SCAN_MINUS_TRIGGER, ON);
        } else {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
            SetTrigger(SCAN_Q_EXIT_TRIGGER, ON);
        }
    }
    cycle = E2_CYCLE_MODEL_2;
}

static void M2StepE2FPScanQ(void) {
    if (TestTrigger(SCAN_Q_EXIT_TRIGGER)) {
        M2CopyReg(&mar, &mars[OR2_MAR]);
        if (!M2Fetch()) return;         // low-order P mantissa digit for the sign
        if (M2MARDigit() & FLAG_MASK) {
            SetTrigger(HP_TRIGGER, OFF);
        }
        M2EnterICycle();                // Q is insignificant, the result is P
    } else {
        SetTrigger(EZ_TRIGGER, OFF);
        M2CountCR1();
        if ((mars[CR1_MAR].value == 0) && !TestTrigger(D_GT_99_TRIGGER)) {
            M2EnterFPFractionAdd();
        } else {
            cycle = E1_CYCLE_MODEL_2;
        }
    }
}

// Scan zero:  scan P via PR1 for the first significant digit (ILD 10.00.82.1)
static void M2StepE1FPScanZero(void) {
    SetTrigger(EZ_TRIGGER, OFF);
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SCAN_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (!M2Fetch()) return;
    int digit = M2MARDigit();
    if (digit & DIGIT_MASK) {
        SetTrigger(SIG_DIGIT_TRIGGER, ON);
        M2DecrReg(&mars[PR1_MAR], 1);
    } else {
        M2IncrReg(&mars[PR1_MAR], 1);
    }
    if (digit & FLAG_MASK) {
        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
            SetTrigger(SCAN_MINUS_TRIGGER, !(TestTrigger(HP_TRIGGER) && TestTrigger(HI_ORDER_ZERO_TRIGGER)));
        } else if (!TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
    }
    cycle = E2_CYCLE_MODEL_2;
}

static void M2StepE2FPScanZero(void) {
    if (!TestTrigger(SIG_DIGIT_TRIGGER)) {
        M2IncrReg(&mars[CR1_MAR], 1);
        cycle = E1_CYCLE_MODEL_2;
    } else {
        M2CopyReg(&mar, &mars[PR1_MAR]);
        if (!M2Fetch()) return;
        M2IncrReg(&mars[PR1_MAR], 1);
        if (!TestTrigger(FIELD_MK_1_TRIGGER)) {
            M2EnterFPShift();
        }
    }
}

// Exponent transmit:  read via OR4 (ILD 10.00.81.1)
static void M2StepE1FPExponentTransmit(void) {
    if (TestTrigger(EXMIT_ENT_TRIGGER)) {
        M2EnterTransmit();
    }
    M2CopyReg(&mar, &mars[OR4_MAR]);
    if (!M2Fetch()) return;
    M2SetDREven(M2MBRDigit(TRUE));
    if (M2MAREven()) {
        M2DecrReg(&mars[OR4_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mars[OR4_MAR], TestTrigger(FIRST_CYCLE_TRIGGER) ? 2 : 1);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Exponent transmit:  store via OR3 (set from OR5), two digits only (ILD 10.00.81.1)
static void M2StepE2FPExponentTransmit(void) {
    int digit = 0;
    int nextCycle = E2_CYCLE_MODEL_2;

    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
        digit = M2GetDROdd();
    } else {
        digit = M2ShiftDREvenOdd();
        nextCycle = E1_CYCLE_MODEL_2;
    }
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        M2CopyReg(&mars[OR3_MAR], &mars[OR5_MAR]);
    }
    M2CopyReg(&mar, &mars[OR3_MAR]);
    if (!M2Fetch()) return;
    if (!M2Store(digit)) return;
    M2DecrReg(&mars[OR3_MAR], 1);
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        cycle = nextCycle;
    } else {
        SetTrigger(FIELD_MK_1_TRIGGER, ON);
        M2EnterFPScan();                // scan P
    }
}

// Result transmit:  read via OR1, HP from the Q sign (ILD 10.00.83.1)
static void M2StepE1FPResultTransmit(void) {
    if (TestTrigger(EXMIT_ENT_TRIGGER)) {
        M2EnterTransmit();
    }
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    bool even = M2MAREven();
    M2SetDREven(M2MBRDigit(TRUE));
    if (even) {
        M2DecrReg(&mars[OR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mars[OR1_MAR], 2);
    }
    if (TestTrigger(FIRST_CYCLE_TRIGGER) && (opCode != FDIV_OPCODE) && (M2MBRDigit(even) & FLAG_MASK)) {
        M2FlipTrigger(HP_TRIGGER);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Result transmit:  store via OR2, sign from HP (ILD 10.00.83.1)
static void M2StepE2FPResultTransmit(void) {
    int digit = 0;
    int nextCycle = 0;

    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
        digit = M2GetDROdd();
    } else {
        digit = M2ShiftDREvenOdd();
        nextCycle = E1_CYCLE_MODEL_2;
    }
    M2CopyReg(&mar, &mars[OR2_MAR]);
    if (!M2Fetch()) return;
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (opCode == FSUB_OPCODE) {
            M2FlipTrigger(HP_TRIGGER);
        }
        if (TestTrigger(HP_TRIGGER)) {
            digit &= ~FLAG_MASK;
        } else {
            digit |= FLAG_MASK;
        }
    }
    if (!M2Store(digit)) return;
    M2DecrReg(&mars[OR2_MAR], 1);
    if (TestTrigger(FL_1_TRIGGER) && !TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        SetTrigger(FIELD_MK_1_TRIGGER, ON);
        M2EnterICycle();
    } else if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// False transmit (FDIV):  scan the dividend via PR1 (ILD 10.00.91.1)
static void M2StepE1FPFalseTransmit(void) {
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(FALSE_XMIT_ENTRY_TRIGGER, OFF);
        M2CopyReg(&mars[OR1_MAR], &mar);
    }
    if (!M2Fetch()) return;
    M2SetDREven(M2MBRDigit(TRUE));
    if (M2MAREven()) {
        M2DecrReg(&mars[PR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mars[PR1_MAR], 2);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// False transmit (FDIV):  count OR2 down from 00099 to position the dividend (ILD 10.00.91.1)
static void M2StepE2FPFalseTransmit(void) {
    int nextCycle = 0;

    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
        (void)M2GetDROdd();
    } else {
        (void)M2ShiftDREvenOdd();
        nextCycle = E1_CYCLE_MODEL_2;
    }
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        M2SetRegValue(&mar, 99);
    } else {
        M2CopyReg(&mar, &mars[OR2_MAR]);
    }
    if (!M2Fetch()) return;             // memory data not used
    M2CopyReg(&mars[OR3_MAR], &mar);
    M2DecrReg(&mar, 1);

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) || !TestTrigger(FL_1_TRIGGER)) {
        M2CopyReg(&mars[OR2_MAR], &mar);
        if (nextCycle != 0) {
            cycle = nextCycle;
        }
    } else {                            // dividend field mark
        SetTrigger(FIELD_MK_1_TRIGGER, ON);
        if (!TestTrigger(EXP_MODIFY_REQD_TRIGGER)) {
            M2CopyReg(&mars[OR2_MAR], &mar);
        }
        if (!TestTrigger(FALSE_XMIT_ENTRY_TRIGGER)) {
            M2EnterFPLD();
        }
    }
}

// FSL shift:  read forward via PR1 (ILD 10.00.84.1)
static void M2StepE1FPShift05(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SHIFT_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (!M2Fetch()) return;
    M2SetDREven(M2MBRDigit(FALSE));
    if (!M2MAREven()) {
        M2IncrReg(&mars[PR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(TRUE));
        M2IncrReg(&mars[PR1_MAR], 2);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// FSL shift:  store forward via OR2, then zero fill (ILD 10.00.84.1)
static void M2StepE2FPShift05(void) {
    int digit = 0;
    int nextCycle = 0;

    M2CopyReg(&mar, &mars[OR2_MAR]);
    if (!M2Fetch()) return;

    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        // Zero fill
        digit = M2MARDigit();
        if (!(digit & FLAG_MASK)) {
            digit = 0;
        } else {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
            if (TestTrigger(SCAN_MINUS_TRIGGER)) {
                digit = FLAG_MASK;      // flag in negative low-order digit
            }
            M2EnterICycle();
        }
        if (!M2Store(digit)) return;
        M2IncrReg(&mars[OR2_MAR], 1);
    } else {
        // Mantissa transfer
        if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
            SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
            digit = M2GetDROdd();
        } else {
            digit = M2ShiftDREvenOdd();
            nextCycle = E1_CYCLE_MODEL_2;
        }
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            digit |= FLAG_MASK;         // flag on the high-order digit
        } else {
            digit &= ~FLAG_MASK;
            if (TestTrigger(FL_1_TRIGGER)) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                nextCycle = 0;          // stay in E-2 for zero fill
                if (TestTrigger(HI_ORDER_ZERO_TRIGGER) && !TestTrigger(SCAN_MINUS_TRIGGER)) {
                    SetTrigger(EXTRA_SFT_CYC_TRIGGER, ON);
                }
            }
        }
        if (!TestTrigger(EXTRA_SFT_CYC_TRIGGER)) {
            if (!M2Store(digit)) return;
            M2IncrReg(&mars[OR2_MAR], 1);
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// FSR shift:  read via OR1 (MBR fetched by the caller) (ILD 10.00.84.1)
static void M2StepE1FPShift08(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SHIFT_ENTRY_TRIGGER, OFF);
    }
    M2SetDREven(M2MBRDigit(TRUE));
    if (M2MAREven()) {
        M2DecrReg(&mars[OR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mars[OR1_MAR], 2);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// FSR shift:  store via OR2 (MBR fetched by the caller), then zero fill (ILD 10.00.84.1)
static void M2StepE2FPShift08(bool even) {
    int digit = 0;
    int nextCycle = 0;

    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        // Zero fill, clearing the old field mark
        if (M2MBRDigit(even) & FLAG_MASK) {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
            M2EnterICycle();
        }
    } else {
        // Mantissa transfer
        if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
            SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
            digit = M2GetDROdd();
        } else {
            digit = M2ShiftDREvenOdd();
            nextCycle = E1_CYCLE_MODEL_2;
        }
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            digit = (digit & ~FLAG_MASK) | (M2MBRDigit(even) & FLAG_MASK);  // keep the sign
        } else if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
            digit |= FLAG_MASK;
            nextCycle = 0;              // stay in E-2 for zero fill
        } else {
            digit &= ~FLAG_MASK;
        }
    }
    if (!M2Store(digit)) return;
    M2DecrReg(&mars[OR2_MAR], 1);
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Shift right P (FADD/FSUB alignment):  read via PR1 (ILD 10.00.84.1)
static void M2StepE1FPShiftRight(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SHIFT_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (!M2Fetch()) return;
    M2SetDREven(M2MBRDigit(TRUE));
    if (M2MAREven()) {
        M2DecrReg(&mars[PR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mars[PR1_MAR], 2);
    }
    if (TestTrigger(NORM_SHIFT_R_TRIGGER) && TestTrigger(FORCE_FLAG_1_TRIGGER)) {
        SetTrigger(FIELD_MK_1_TRIGGER, OFF);
        M2ResetDROdd();
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Shift right P (FADD/FSUB alignment):  store via PR2, then zero fill (ILD 10.00.84.1)
static void M2StepE2FPShiftRightP(void) {
    int digit = 0;
    int nextCycle = 0;

    M2CopyReg(&mar, &mars[PR2_MAR]);
    if (!M2Fetch()) return;
    bool even = M2MAREven();

    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        // Zero fill
        if (M2MBRDigit(even) & FLAG_MASK) {
            digit |= FLAG_MASK;
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
            M2EnterFPFractionAdd();
        }
    } else {
        // Mantissa transfer
        if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
            SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
            digit = M2GetDROdd();
        } else {
            digit = M2ShiftDREvenOdd();
            nextCycle = E1_CYCLE_MODEL_2;
        }
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            digit = (digit & ~FLAG_MASK) | (M2MBRDigit(even) & FLAG_MASK);  // keep the sign
        } else {
            digit &= ~FLAG_MASK;
        }
        if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
            nextCycle = 0;              // stay in E-2 for zero fill
        }
    }
    if (!M2Store(digit)) return;
    M2DecrReg(&mars[PR2_MAR], 1);
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Normalize shift right (fraction add carry):  store via PR2, then force a high-order 1 (ILD 10.00.84.1)
static void M2StepE2FPShiftRightNormalize(void) {
    int digit = 0;
    int nextCycle = 0;

    M2CopyReg(&mar, &mars[PR2_MAR]);
    if (!M2Fetch()) return;
    bool even = M2MAREven();

    if (TestTrigger(FORCE_FLAG_1_TRIGGER) && !TestTrigger(FIELD_MK_1_TRIGGER)) {
        // High-order 1 from the fraction add carry
        digit = 1 | FLAG_MASK;
        SetTrigger(FIELD_MK_2_TRIGGER, ON);
        M2EnterICycle();
    } else {
        // Mantissa transfer
        if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
            SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
            digit = M2GetDROdd();
        } else {
            digit = M2ShiftDREvenOdd();
            nextCycle = E1_CYCLE_MODEL_2;
        }
        if (!TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            if (TestTrigger(FL_1_TRIGGER)) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
            }
        }
        if (TestTrigger(FIELD_MK_1_TRIGGER)) {
            digit &= ~FLAG_MASK;        // clear the original field mark
            SetTrigger(FORCE_FLAG_1_TRIGGER, ON);
            nextCycle = E1_CYCLE_MODEL_2;
        } else {
            digit = (digit & ~FLAG_MASK) | (M2MBRDigit(even) & FLAG_MASK);
        }
    }
    if (!M2Store(digit)) return;
    if (!TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        M2DecrReg(&mars[PR2_MAR], 1);   // not on the first cycle:  1 digit right shift
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Normalize shift left:  read forward via PR1 (ILD 10.00.84.1)
static void M2StepE1FPShiftLeft(void) {
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(SHIFT_ENTRY_TRIGGER, OFF);
    }
    M2CopyReg(&mar, &mars[PR1_MAR]);
    if (!M2Fetch()) return;
    M2SetDREven(M2MBRDigit(FALSE));
    if (!M2MAREven()) {
        M2IncrReg(&mars[PR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(TRUE));
        M2IncrReg(&mars[PR1_MAR], 2);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Normalize shift left:  store forward via PR2, then zero fill (ILD 10.00.84.1)
static void M2StepE2FPShiftLeftNormalize(void) {
    int digit = 0;
    int nextCycle = 0;

    M2CopyReg(&mar, &mars[PR2_MAR]);
    if (!M2Fetch()) return;

    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        // Zero fill
        digit = M2MARDigit();
        if (!(digit & FLAG_MASK)) {
            digit = 0;
        } else {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
            M2EnterFPExponentModify();
            if (TestTrigger(SCAN_MINUS_TRIGGER)) {
                digit = FLAG_MASK;      // flag in negative low-order digit
            } else {
                return;                 // flag in high-order exponent digit
            }
        }
        if (!M2Store(digit)) return;
        M2IncrReg(&mars[PR2_MAR], 1);
    } else {
        // Mantissa transfer
        if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
            SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
            digit = M2GetDROdd();
        } else {
            digit = M2ShiftDREvenOdd();
            nextCycle = E1_CYCLE_MODEL_2;
        }
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            digit |= FLAG_MASK;         // flag on the high-order digit
        } else {
            digit &= ~FLAG_MASK;
            if (TestTrigger(FL_1_TRIGGER)) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                nextCycle = 0;          // stay in E-2 for zero fill
                if (TestTrigger(HI_ORDER_ZERO_TRIGGER) && !TestTrigger(SCAN_MINUS_TRIGGER)) {
                    SetTrigger(EXTRA_SFT_CYC_TRIGGER, ON);
                }
            }
        }
        if (!TestTrigger(EXTRA_SFT_CYC_TRIGGER)) {
            if (!M2Store(digit)) return;
            M2IncrReg(&mars[PR2_MAR], 1);
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Exponent add/subtract/compare:  read via OR1 (ILD 10.00.90.1)
static void M2StepE1FPExponentAdd(void) {
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    bool even = M2MAREven();
    int digit = M2MBRDigit(even);
    if (TestTrigger(ADD_ENT_TRIGGER)) {
        M2EnterAdd();
        SetTrigger(ADD_ENT_TRIGGER, OFF);
    }
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        M2ClearReg(&mars[CR1_MAR]);
        M2ClearReg(&mars[PR1_MAR]);
        M2ClearReg(&mars[PR2_MAR]);
        M2CopyReg(&mars[OR4_MAR], &mar);
        if (digit & FLAG_MASK) {        // negative Q exponent
            M2FlipComp();
            SetTrigger(CARRY_IN_TRIGGER, M2Comp());
        }
    }
    M2ResetDROdd();
    M2SetDREven(M2MBRDigit(TRUE));
    if (even) {
        M2DecrReg(&mars[OR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(digit);
        M2DecrReg(&mars[OR1_MAR], TestTrigger(FIRST_CYCLE_TRIGGER) ? 2 : 1);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Exponent add/subtract/compare:  add via OR2, compare difference in CR1 (ILD 10.00.80.1)
static void M2StepE2FPExponentAdd(void) {
    bool compare = (opCode == FADD_OPCODE) || (opCode == FSUB_OPCODE);
    int nextCycle = 0;

    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    } else {
        (void)M2ShiftDREvenOdd();
        if (!TestTrigger(RE_COMP_TRIGGER)) {
            nextCycle = E1_CYCLE_MODEL_2;
        }
    }
    M2CopyReg(&mar, &mars[OR2_MAR]);
    if (!M2Fetch()) return;
    int digit = M2MARDigit();

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (M2Comp()) {
            SetTrigger(CARRY_IN_TRIGGER, ON);
        }
        if (TestTrigger(RE_COMP_TRIGGER)) {
            // Recomplement starts again with the low-order P digit
            SetTrigger(CARRY_IN_TRIGGER, ON);
            M2SetComp(OFF);
            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
            SetTrigger(P_COMP_TRIGGER, ON);
            M2CopyReg(&mars[OR2_MAR], &mars[OR3_MAR]);
            M2CopyReg(&mar, &mars[OR3_MAR]);
            if (!M2Fetch()) return;
            digit = M2MARDigit();
        } else {
            M2CopyReg(&mars[OR5_MAR], &mar);
            if (digit & FLAG_MASK) {    // negative P exponent
                M2FlipComp();
                SetTrigger(CARRY_IN_TRIGGER, M2Comp());
                M2FlipTrigger(HP_TRIGGER);
            }
        }
    } else {
        if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
        if (digit & FLAG_MASK) {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
        }
    }
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        M2ResetDREven();
        M2SetDREven(0);
        nextCycle = 0;
    }
    if (compare) {
        if (((digit | dr.digit01.value) & DIGIT_MASK) && !M2Comp()) {
            SetTrigger(EZ_TRIGGER, OFF);
        }
    }

    digit = M2AddDigits(digit);
    if (digit & DIGIT_MASK) {
        SetTrigger(EZ_TRIGGER, OFF);
    }
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    M2DecrReg(&mars[OR2_MAR], 1);

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        M2SetRegDigit(&mars[CR1_MAR], 0, digit);
    } else {
        M2SetRegDigit(&mars[CR1_MAR], 1, digit);
        M2CopyReg(&mars[PR1_MAR], &mars[OR2_MAR]);
        M2CopyReg(&mars[PR2_MAR], &mars[OR2_MAR]);
    }
    if (compare) {
        M2CopyReg(&mars[OR3_MAR], &mars[OR2_MAR]);
    } else {
        if (TestTrigger(FIELD_MK_2_TRIGGER) || (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) && !TestTrigger(HP_TRIGGER))) {
            digit |= FLAG_MASK;
        }
        if (!M2Store(digit)) return;
    }

    if (TestTrigger(FIELD_MK_2_TRIGGER)) {
        if (!compare) {
            M2CheckFPExponentOfloUflo();
        }
        if (M2Comp() && !TestTrigger(CARRY_OUT_TRIGGER)) {
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            M2FlipTrigger(HP_TRIGGER);
            SetTrigger(RE_COMP_TRIGGER, ON);
        }
        if (compare) {
            nextCycle = 0;
            if (TestTrigger(CARRY_OUT_TRIGGER) && !M2Comp()) {
                SetTrigger(D_GT_99_TRIGGER, ON);
            } else if (M2Comp() && !TestTrigger(CARRY_OUT_TRIGGER)) {
                SetTrigger(CNTR_COMP_TRIGGER, ON);
            }
            if (TestTrigger(EZ_TRIGGER)) {
                M2EnterFPFractionAdd();         // equal exponents
            } else if (TestTrigger(HP_TRIGGER)) {
                SetTrigger(SCAN_Q_TRIGGER, ON);   // P exponent > Q exponent:  scale Q
                M2EnterFPScan();
            } else {
                M2EnterFPExponentTransmit();    // P exponent < Q exponent:  scale P
            }
        } else if (M2Comp() ? TestTrigger(CARRY_OUT_TRIGGER) : TRUE) {
            nextCycle = 0;
            if (opCode == FMUL_OPCODE) {
                M2EnterFPMultiply();
            } else if (opCode == FDIV_OPCODE) {
                M2EnterFPFractionCompare();
            } else {
                M2Panic("invalid exit from exponent add");
            }
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Exponent modify:  no memory access, DR = 01 or the low-order two digits of CR1 (ILD 10.00.87.1)
static void M2StepE1FPExponentModify(void) {
    if (TestTrigger(ADD_ENT_TRIGGER)) {
        M2EnterAdd();
        SetTrigger(ADD_ENT_TRIGGER, OFF);
        SetTrigger(EXP_MOD_ENTRY_TRIGGER, OFF);
    }
    SetTrigger(FL_2_TRIGGER, ON);
    SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    SetTrigger(CARRY_IN_TRIGGER, OFF);
    if (opCode == FDIV_OPCODE) {
        M2SetComp(OFF);
    }
    if (opCode != FMUL_OPCODE) {
        M2CopyReg(&mar, &mars[CR1_MAR]);
    } else {
        M2CopyReg(&mar, &mars[PR1_MAR]);
        if (TestTrigger(EXP_MODIFY_REQD_TRIGGER)) {
            M2IncrReg(&mar, 1);
        }
        M2CopyReg(&mars[OR1_MAR], &mar);
    }
    if (TestTrigger(HI_ORDER_ZERO_TRIGGER) || ((opCode == FMUL_OPCODE) && TestTrigger(EXP_MODIFY_REQD_TRIGGER))) {
        if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
            M2FlipComp();
        }
    }
    if (TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
        M2SetDRDigits(M2GetRegDigit(&mar, 1), M2GetRegDigit(&mar, 0));
    } else {
        M2SetDRDigits(0, TestTrigger(EXP_MODIFY_REQD_TRIGGER) ? 1 : 0);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Exponent modify:  add via OR2 (from OR5) (ILD 10.00.87.1)
static void M2StepE2FPExponentModify(void) {
    int nextCycle = 0;

    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    } else {
        (void)M2ShiftDREvenOdd();
        if (!TestTrigger(RE_COMP_TRIGGER)) {
            nextCycle = E1_CYCLE_MODEL_2;
        }
    }
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        M2CopyReg(&mar, &mars[OR5_MAR]);
    } else {
        M2CopyReg(&mar, &mars[OR2_MAR]);
    }
    if (!M2Fetch()) return;
    int digit = M2MARDigit();

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (M2Comp()) {
            SetTrigger(CARRY_IN_TRIGGER, ON);
        }
        if (TestTrigger(RE_COMP_TRIGGER)) {
            // Recomplement starts again with the low-order exponent digit
            SetTrigger(CARRY_IN_TRIGGER, ON);
            M2SetComp(OFF);
            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
            SetTrigger(P_COMP_TRIGGER, ON);
            M2CopyReg(&mars[OR2_MAR], &mars[OR5_MAR]);
            M2CopyReg(&mar, &mars[OR5_MAR]);
            if (!M2Fetch()) return;
            digit = M2MARDigit();
        } else {
            if (digit & FLAG_MASK) {    // negative exponent
                M2FlipComp();
                SetTrigger(CARRY_IN_TRIGGER, M2Comp());
                M2FlipTrigger(HP_TRIGGER);
            }
        }
    } else {
        if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
        if (digit & FLAG_MASK) {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
        }
    }
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        M2ResetDREven();
        M2SetDREven(0);
        nextCycle = 0;
    }

    digit = M2AddDigits(digit);         // E/Z is not changed
    if (TestTrigger(FIELD_MK_2_TRIGGER) || (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) && !TestTrigger(HP_TRIGGER))) {
        digit |= FLAG_MASK;
    }
    if (!M2Store(digit)) return;
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    M2DecrReg(&mar, 1);
    M2CopyReg(&mars[OR2_MAR], &mar);
    if (TestTrigger(NORM_SHIFT_R_TRIGGER)) {
        M2CopyReg(&mars[PR1_MAR], &mar);
        M2CopyReg(&mars[PR2_MAR], &mar);
    }

    if (TestTrigger(FIELD_MK_2_TRIGGER)) {
        M2CheckFPExponentOfloUflo();
        bool oflowCorrect = TestTrigger(OFLO_CORR_TRIGGER) && TestTrigger(EXP_MODIFY_TRIGGER) &&
                            TestTrigger(EXP_MODIFY_REQD_TRIGGER);
        if (oflowCorrect) {
            SetTrigger(OFLO_UNFLO_TRIGGER, OFF);
            SetTrigger(UNFLO_ZERO_TRIGGER, OFF);
        }
        if (M2Comp() && !TestTrigger(CARRY_OUT_TRIGGER)) {
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            M2FlipTrigger(HP_TRIGGER);
            if (!oflowCorrect) {
                SetTrigger(RE_COMP_TRIGGER, ON);
            }
        }
        if ((M2Comp() ? TestTrigger(CARRY_OUT_TRIGGER) : TRUE) || oflowCorrect) {
            nextCycle = 0;
            SetTrigger(HP_TRIGGER, TestTrigger(HP_AUX_TRIGGER));
            if (TestTrigger(EZ_TRIGGER) || TestTrigger(OFLO_UNFLO_TRIGGER) || TestTrigger(UNFLO_ZERO_TRIGGER)) {
                M2EnterFPDigitForce();
                if (TestTrigger(EZ_TRIGGER) && ((opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE))) {
                    SetTrigger(UNFLO_ZERO_TRIGGER, OFF);
                }
            } else if (TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
                M2EnterICycle();
            } else if ((opCode == FMUL_OPCODE) || (opCode == FDIV_OPCODE)) {
                M2EnterFPResultTransmit();
            } else if (TestTrigger(NORM_SHIFT_R_TRIGGER)) {
                M2EnterFPShift();
            } else {
                M2Panic("invalid exit from exponent modify");
            }
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Fraction add/compare:  read via OR1, Q sign from SCAN MINUS when Q was scanned (ILD 10.00.85.1)
static void M2StepE1FPFractionAdd(void) {
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    bool even = M2MAREven();
    int digit = M2MBRDigit(even);

    if (TestTrigger(ADD_ENT_TRIGGER)) {
        M2EnterAdd();
        SetTrigger(ADD_ENT_TRIGGER, OFF);
        SetTrigger(FRAC_ADD_ENTRY_TRIGGER, OFF);
        SetTrigger(FRAC_COMPR_ENTRY_TRIGGER, OFF);
    }
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        if (TestTrigger(ADD_MODE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER) && TestTrigger(FRAC_ADD_MODE_TRIGGER)) {
            if (TestTrigger(SCAN_Q_TRIGGER) ? TestTrigger(SCAN_MINUS_TRIGGER) : ((digit & FLAG_MASK) != 0)) {
                M2FlipComp();
                SetTrigger(CARRY_IN_TRIGGER, M2Comp());
            }
        }
        if (TestTrigger(FRAC_COMPARE_MODE_TRIGGER)) {
            M2CopyReg(&mars[OR4_MAR], &mar);
        }
    }
    M2ResetDROdd();
    M2SetDREven(M2MBRDigit(TRUE));
    if (even) {
        M2DecrReg(&mars[OR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(digit);
        M2DecrReg(&mars[OR1_MAR], 2);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Fraction add/compare:  add via OR2, then normalize or exit (ILD 10.00.85.1)
static void M2StepE2FPFractionAdd(void) {
    bool compare = TestTrigger(FRAC_COMPARE_MODE_TRIGGER);
    int nextCycle = 0;

    M2CopyReg(&mar, &mars[OR2_MAR]);
    if (!M2Fetch()) return;
    int digit = M2MARDigit();

    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    } else {
        (void)M2ShiftDREvenOdd();
        if (!TestTrigger(RE_COMP_TRIGGER)) {
            nextCycle = E1_CYCLE_MODEL_2;
        }
    }

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (M2Comp()) {
            SetTrigger(CARRY_IN_TRIGGER, ON);
        }
        if (TestTrigger(RE_COMP_TRIGGER)) {
            // Recomplement starts again with the low-order P digit
            SetTrigger(CARRY_IN_TRIGGER, ON);
            M2SetComp(OFF);
            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
            SetTrigger(P_COMP_TRIGGER, ON);
            M2CopyReg(&mars[OR2_MAR], &mars[OR3_MAR]);
            M2CopyReg(&mar, &mars[OR3_MAR]);
            if (!M2Fetch()) return;
            digit = M2MARDigit();
        } else if ((digit & FLAG_MASK) && !compare) {
            M2FlipComp();               // negative P mantissa
            SetTrigger(CARRY_IN_TRIGGER, M2Comp());
            M2FlipTrigger(HP_TRIGGER);
        }
        if (TestTrigger(FL_1_TRIGGER) && TestTrigger(SCAN_Q_TRIGGER) && !compare) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);    // end of the scanned Q field can be on the first digit
        }
    } else {
        if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
        if (digit & FLAG_MASK) {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
        }
    }
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        M2ResetDREven();
        M2SetDREven(0);
        nextCycle = 0;
    }
    if (compare) {
        if (((digit | dr.digit01.value) & DIGIT_MASK) && !M2Comp()) {
            SetTrigger(EZ_TRIGGER, OFF);
        }
    } else {
        M2CopyReg(&mars[PR1_MAR], &mar);
        M2CopyReg(&mars[PR2_MAR], &mar);
        SetTrigger(CNTR_COMP_TRIGGER, OFF);
    }

    digit = M2AddDigits(digit);
    if (digit & DIGIT_MASK) {
        SetTrigger(EZ_TRIGGER, OFF);
    }
    if (!compare) {
        if (TestTrigger(FIELD_MK_2_TRIGGER) || (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) && !TestTrigger(HP_TRIGGER))) {
            digit |= FLAG_MASK;
        }
        if (!M2Store(digit)) return;
    }
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    M2DecrReg(&mars[OR2_MAR], 1);

    if (TestTrigger(FIELD_MK_2_TRIGGER)) {
        if (M2Comp() && !TestTrigger(CARRY_OUT_TRIGGER)) {
            SetTrigger(RE_COMP_TRIGGER, ON);
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            M2FlipTrigger(HP_TRIGGER);
        }
        if ((M2Comp() ? TestTrigger(CARRY_OUT_TRIGGER) : TRUE) || compare) {
            nextCycle = 0;
            if (compare) {
                M2EnterFPFalseTransmit();
                if (TestTrigger(CARRY_OUT_TRIGGER)) {
                    SetTrigger(EXP_MODIFY_REQD_TRIGGER, ON);
                }
            } else if (TestTrigger(CARRY_OUT_TRIGGER) && !M2Comp()) {
                // Carry out of the high-order digit:  normalize right
                M2EnterFPExponentModify();
                SetTrigger(NORM_SHIFT_R_TRIGGER, ON);
                SetTrigger(EXP_MODIFY_REQD_TRIGGER, ON);
                SetTrigger(EZ_TRIGGER, OFF);
            } else if (digit & DIGIT_MASK) {
                M2EnterICycle();                // high-order digit not zero:  done
            } else if (TestTrigger(EZ_TRIGGER)) {
                M2EnterFPDigitForce();          // result zero
            } else {
                SetTrigger(HI_ORDER_ZERO_TRIGGER, ON);
                M2EnterFPScan();                // normalize left
            }
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Digit force:  store floating zero or infinity via OR5, no E-1 cycles (ILD 10.00.88.1)
static void M2StepE2FPDigitForce(void) {
    SetTrigger(DIGIT_FORCE_ENTRY_TRIGGER, OFF);
    M2CopyReg(&mar, &mars[OR5_MAR]);
    if (!M2Fetch()) return;
    if (!(mqr.digit.value & 0x4)) {
        M2IncrMQ();
    }
    int mq = mqr.digit.value;
    int digit = ((mq < 3) || !(TestTrigger(UNFLO_ZERO_TRIGGER) || TestTrigger(EZ_TRIGGER))) ? 9 : 0;
    if (TestTrigger(UNFLO_ZERO_TRIGGER)) {
        SetTrigger(EZ_TRIGGER, ON);
    }
    switch (mq) {
        case 1:     // exponent sign
            if (!TestTrigger(OFLO_UNFLO_TRIGGER)) digit |= FLAG_MASK;
            break;
        case 2:     // exponent field mark
            digit |= FLAG_MASK;
            break;
        case 3:     // mantissa sign
            if (!(TestTrigger(EZ_TRIGGER) || TestTrigger(HP_AUX_TRIGGER))) digit |= FLAG_MASK;
            break;
        case 4:     // mantissa field mark & done
            if (M2MARDigit() & FLAG_MASK) {
                digit |= FLAG_MASK;
                M2EnterICycle();
            }
            break;
        default:
            M2Panic("invalid digit force count");
            break;
    }
    if (!M2Store(digit)) return;
    M2DecrReg(&mars[OR5_MAR], 1);
}

// ---------------------------------  Model 2 arithmetic sub-operations  ---------------------------------

// Add, Subtract, Compare E-2:  add via OR2 (MBR fetched by the caller)
static void M2StepE2Addition(bool compare, bool even) {
    int nextCycle = 0;
    int digit = M2MBRDigit(even);

    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    } else {
        (void)M2ShiftDREvenOdd();
        if (!TestTrigger(RE_COMP_TRIGGER)) {
            nextCycle = E1_CYCLE_MODEL_2;
        }
    }

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (M2Comp()) {
            SetTrigger(CARRY_IN_TRIGGER, ON);
        }
        if (TestTrigger(RE_COMP_TRIGGER)) {
            // Recomplement starts again with the low-order P digit
            SetTrigger(CARRY_IN_TRIGGER, ON);
            M2SetComp(OFF);
            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
            SetTrigger(P_COMP_TRIGGER, ON);
            M2CopyReg(&mars[OR2_MAR], &mars[OR3_MAR]);
            M2CopyReg(&mar, &mars[OR3_MAR]);
            if (!M2Fetch()) return;
            digit = M2MARDigit();
        } else if (digit & FLAG_MASK) {     // negative P field
            M2FlipComp();
            SetTrigger(CARRY_IN_TRIGGER, M2Comp());
            M2FlipTrigger(HP_TRIGGER);
        }
    } else {
        if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
        if (digit & FLAG_MASK) {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
        }
    }
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        M2ResetDREven();
        M2SetDREven(0);                 // addend is zero after the Q field mark
        nextCycle = 0;
    }

    // Compare early exit:  P or Q not zero
    if (compare) {
        if (((digit | dr.digit01.value) & DIGIT_MASK) && !M2Comp()) {
            SetTrigger(EZ_TRIGGER, OFF);
            M2EnterICycle();
            return;
        }
    }

    digit = M2AddDigits(digit);
    if (digit & DIGIT_MASK) {
        SetTrigger(EZ_TRIGGER, OFF);
    }
    if (!compare) {
        if (TestTrigger(FIELD_MK_2_TRIGGER) || (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) && !TestTrigger(HP_TRIGGER))) {
            digit |= FLAG_MASK;
        }
        if (!M2Store(digit)) return;
    }
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    M2DecrReg(&mars[OR2_MAR], 1);

    if (TestTrigger(FIELD_MK_2_TRIGGER)) {
        if (!TestTrigger(FIELD_MK_1_TRIGGER) || (TestTrigger(CARRY_OUT_TRIGGER) && !M2Comp() && !compare)) {
            SetTrigger(ARITH_CHK_TRIGGER, ON);
        }
        if (M2Comp() && !TestTrigger(CARRY_OUT_TRIGGER)) {
            SetTrigger(RE_COMP_TRIGGER, ON);
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            M2FlipTrigger(HP_TRIGGER);
        }
        if ((M2Comp() ? TestTrigger(CARRY_OUT_TRIGGER) : TRUE) || compare) {
            M2EnterICycle();
            nextCycle = 0;
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Multiply E-1:  fetch the multiplier digit to MQ
static void M2StepE1Multiply(void) {
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    int digit = M2MARDigit();

    SetTrigger(MC_1_TRIGGER, OFF);
    SetTrigger(MC_2_TRIGGER, OFF);
    M2ResetDROdd();
    M2SetDREven(0);
    if (!TestTrigger(EXP_MOD_ENTRY_TRIGGER)) {
        SetTrigger(MULTIPLY_UNITS_TRIGGER, ON);
        SetMQR(digit & DIGIT_MASK);
        SetTrigger(FIELD_MK_2_TRIGGER, OFF);
        if (digit & FLAG_MASK) {
            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                M2FlipTrigger(HP_TRIGGER);      // multiplier sign
            } else {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);    // last multiplier digit
            }
        }
    }
    M2DecrReg(&mars[OR1_MAR], 1);
    cycle = E3_CYCLE_MODEL_2;
}

// Multiply E-2:  add the product digits into the product area
static void M2StepE2Multiply(void) {
    if (TestTrigger(MULTIPLY_UNITS_TRIGGER)) {
        if (opCode == OTD_OPCODE) {
            M2SetRegValue(&mar, 99);    // product area address reset on each OTD cycle
        } else {
            M2CopyReg(&mar, &mars[PR1_MAR]);
            M2DecrReg(&mars[PR1_MAR], 1);
        }
    } else {
        M2CopyReg(&mar, &mars[PR2_MAR]);
    }
    if (!M2Fetch()) return;
    int digit = M2MARDigit();

    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {      // first E-2 cycle
        M2CopyReg(&mars[PR2_MAR], &mar);
        M2DecrReg(&mars[PR2_MAR], 1);
        SetTrigger(CARRY_OUT_TRIGGER, TestTrigger(MC_2_TRIGGER));
    } else {                                      // second (and third) E-2 cycle
        (void)M2ShiftDREvenOdd();
        M2SetDREven(0);
    }
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    digit = M2AddDigits(digit);
    if ((digit & DIGIT_MASK) && !TestTrigger(EXP_MODIFY_TRIGGER)) {
        SetTrigger(EZ_TRIGGER, OFF);
    }
    if (!TestTrigger(HP_TRIGGER) &&
        (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) || ((opCode == OTD_OPCODE) && TestTrigger(MULTIPLY_UNITS_TRIGGER)))) {
        digit |= FLAG_MASK;                     // product sign
    }
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        if ((opCode == FMUL_OPCODE) && TestTrigger(FIELD_MK_1_TRIGGER) && TestTrigger(FIELD_MK_2_TRIGGER) &&
            !TestTrigger(CARRY_OUT_TRIGGER) && !TestTrigger(MC_1_TRIGGER) && (dr.digit10.value == 0)) {
            SetTrigger(EXP_MODIFY_REQD_TRIGGER, ON);
            digit |= FLAG_MASK;                 // product field mark
        }
    } else {
        SetTrigger(MC_2_TRIGGER, TestTrigger(MC_1_TRIGGER));   // propagate the carry two cycles ahead
        SetTrigger(MC_1_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
        if (TestTrigger(FIELD_MK_2_TRIGGER) && TestTrigger(FIELD_MK_1_TRIGGER)) {
            digit |= FLAG_MASK;                 // product field mark
        }
    }
    if (!M2Store(digit)) return;

    SetTrigger(MULTIPLY_UNITS_TRIGGER, OFF);
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);   // stay in E-2 for the second cycle
    } else if (TestTrigger(FIELD_MK_2_TRIGGER)) {
        if (TestTrigger(MC_2_TRIGGER)) {
            SetTrigger(CARRY_OUT_TRIGGER, ON);  // stay in E-2 for a third cycle to add the final carry
        } else if (TestTrigger(FIELD_MK_1_TRIGGER)) {
            if (opCode == FMUL_OPCODE) {
                M2EnterFPExponentModify();
            } else {
                M2EnterICycle();
            }
        } else {
            cycle = E1_CYCLE_MODEL_2;           // next multiplier digit
        }
    } else if ((mqr.digit.value == 0) && !TestTrigger(FIELD_MK_1_TRIGGER) && (opCode != OTD_OPCODE)) {
        cycle = E1_CYCLE_MODEL_2;               // zero multiplier digit:  next multiplier digit
    } else {
        cycle = E3_CYCLE_MODEL_2;               // next multiplicand digit
    }
}

// Load dividend E-1:  read via OR1
static void M2StepE1LoadDividend(void) {
    if (TestTrigger(EXMIT_ENT_TRIGGER)) {
        M2EnterTransmit();
    }
    M2CopyReg(&mar, &mars[OR1_MAR]);
    if (!M2Fetch()) return;
    M2SetDREven(M2MBRDigit(TRUE));
    if (M2MAREven()) {
        M2DecrReg(&mars[OR1_MAR], 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mars[OR1_MAR], 2);
    }
    cycle = E2_CYCLE_MODEL_2;
}

// Load dividend E-2:  store via OR2, then set the sign at 00099
static void M2StepE2LoadDividend(void) {
    int digit = 0;
    int nextCycle = 0;

    if (TestTrigger(LAST_LD_CYC_TRIGGER)) {          // final cycle
        M2CopyReg(&mar, &mars[PR1_MAR]);
        if (!M2Fetch()) return;                     // product area at 00099
        digit = M2MARDigit();
        if (TestTrigger(FIELD_MK_2_TRIGGER)) {
            if (TestTrigger(DIV_SIGN_TRIGGER)) {
                digit |= FLAG_MASK;                 // quotient sign
            }
            if (TestTrigger(LD_TRIGGER)) {
                M2EnterFPDivide();
            } else {
                M2EnterICycle();
            }
        }
        (void)M2Store(digit);
    } else {                                        // transfer a P digit to the product area
        M2CopyReg(&mar, &mars[OR2_MAR]);
        if (!M2Fetch()) return;
        if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
            SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
            digit = M2GetDROdd();
        } else {
            digit = M2ShiftDREvenOdd();
            nextCycle = E1_CYCLE_MODEL_2;
        }
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {     // first P digit
            digit &= ~FLAG_MASK;
            if (TestTrigger(FL_1_TRIGGER)) {
                SetTrigger(DIV_SIGN_TRIGGER, ON);
            }
        } else if (TestTrigger(FL_1_TRIGGER)) {          // last P digit
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
            SetTrigger(LAST_LD_CYC_TRIGGER, ON);
            SetTrigger(EXMIT_MODE_TRIGGER, OFF);
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
            nextCycle = 0;                              // stay in E-2 for the last cycle
        }
        if (!M2Store(digit)) return;
        M2DecrReg(&mars[OR2_MAR], 1);
        if (nextCycle != 0) {
            cycle = nextCycle;
        }
    }
}

// Divide E-1:  read a divisor digit via OR1 (OR4 for FDIV) then PR1
static void M2StepE1Divide(void) {
    if (TestTrigger(ADD_ENT_TRIGGER)) {             // not set for the first cycle
        SetTrigger(ADD_ENT_TRIGGER, OFF);
        SetTrigger(FIRST_CYCLE_TRIGGER, ON);
        SetTrigger(ADD_MODE_TRIGGER, ON);
        SetTrigger(FIELD_MK_1_TRIGGER, OFF);
        SetTrigger(FIELD_MK_2_TRIGGER, OFF);
        if (!TestTrigger(CARRY_OUT_TRIGGER)) {
            M2SetComp(OFF);                         // add correction cycle
        }
    }
    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(FDIV_ENTRY_TRIGGER, OFF);
        M2CopyReg(&mar, &mars[TestTrigger(FDIV_TRIGGER) ? OR4_MAR : OR1_MAR]);
    } else {
        M2CopyReg(&mar, &mars[PR1_MAR]);
    }
    if (!M2Fetch()) return;
    M2ResetDROdd();
    M2SetDREven(M2MBRDigit(TRUE));
    if (M2MAREven()) {
        M2DecrReg(&mar, 1);
    } else {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
        M2SetDROdd(M2MBRDigit(FALSE));
        M2DecrReg(&mar, 2);
    }
    M2CopyReg(&mars[PR1_MAR], &mar);
    cycle = E2_CYCLE_MODEL_2;
}

// Divide E-2:  subtract (or add back) the divisor from the dividend via OR2 (PR2 for DTO)
static void M2StepE2Divide(void) {
    int nextCycle = 0;
    bool dto = (opCode == DTO_OPCODE);

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        SetTrigger(CARRY_IN_TRIGGER, M2Comp());     // preset carry on the first cycle
        if (dto) {
            M2SetRegValue(&mar, 99);
            M2CopyReg(&mars[PR2_MAR], &mar);
        } else {
            M2CopyReg(&mar, &mars[OR3_MAR]);        // dividend digit address
            M2CopyReg(&mars[OR2_MAR], &mar);
        }
    } else if (dto) {
        M2CopyReg(&mar, &mars[PR2_MAR]);
    } else {
        M2CopyReg(&mar, &mars[OR2_MAR]);
    }
    if (!M2Fetch()) return;
    bool even = M2MAREven();
    int digit = M2MBRDigit(even);

    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    } else {
        (void)M2ShiftDREvenOdd();
        nextCycle = E1_CYCLE_MODEL_2;
    }

    digit = M2AddDigits(digit);
    if (TestTrigger(DIV_LAST_CYC_TRIGGER) || dto) {
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            digit |= M2MBRDigit(even) & FLAG_MASK;  // keep the remainder sign
        } else if (TestTrigger(FL_1_TRIGGER)) {
            digit |= FLAG_MASK;                     // remainder field mark
        }
    }
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    if (!M2Store(digit)) return;
    if (dto) {
        M2DecrReg(&mars[PR2_MAR], 1);
    } else {
        M2DecrReg(&mars[OR2_MAR], 1);
    }

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {             // first cycle of a divide cycle
        if (TestTrigger(DIV_LAST_CYC_TRIGGER) && !M2Comp()) {  // last divide cycle, add mode
            if (TestTrigger(FL_1_TRIGGER)) {
                M2FlipTrigger(HP_TRIGGER);                  // negative divisor
            }
            if (M2MBRDigit(even) & FLAG_MASK) {
                M2FlipTrigger(HP_TRIGGER);                  // negative dividend
            }
        }
    } else if (TestTrigger(FIELD_MK_1_TRIGGER)) {            // extra cycle for the borrow/carry
        SetTrigger(FIELD_MK_2_TRIGGER, ON);
        if (!M2Comp() && dto) {
            nextCycle = E3_CYCLE_MODEL_2;
        } else {
            SetTrigger(ADD_ENT_TRIGGER, ON);
            if (TestTrigger(CARRY_OUT_TRIGGER)) {           // still positive
                if (mqr.digit.value < (dto ? 7 : 9)) {
                    M2IncrMQ();                             // count the quotient digit
                    nextCycle = E1_CYCLE_MODEL_2;           // and subtract again
                } else {                                    // too many subtractions:  overflow
                    SetMQR(dto ? 8 : 10);
                    SetTrigger(ARITH_CHK_TRIGGER, ON);
                    nextCycle = 0;
                    M2EnterICycle();
                }
            } else {
                nextCycle = E1_CYCLE_MODEL_2;               // negative:  add correction cycle
            }
        }
    } else if (TestTrigger(FL_1_TRIGGER)) {                  // end of the divisor field
        SetTrigger(FIELD_MK_1_TRIGGER, ON);
        if (M2Comp() || dto) {
            M2ResetDREven();
            M2SetDREven(0);                                 // one more cycle for the borrow/carry
            nextCycle = 0;
        } else {                                            // end of an add correction cycle
            SetTrigger(FIELD_MK_2_TRIGGER, ON);
            nextCycle = E3_CYCLE_MODEL_2;
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Branch and Modify Index Register E-2 (BX, BXM, BCX, BCXM):  add Q to the index register
static void M2StepE2ModifyIndex(void) {
    int nextCycle = 0;

    SetTrigger(CARRY_OUT_TRIGGER, OFF);
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        M2SetIndexMAR();
        M2CopyReg(&mars[PR2_MAR], &mar);
    } else {
        M2CopyReg(&mar, &mars[PR2_MAR]);
    }
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
    } else {
        (void)M2ShiftDREvenOdd();
        if (!TestTrigger(RE_COMP_TRIGGER)) {
            nextCycle = E1_CYCLE_MODEL_2;
        }
    }
    if (!M2Fetch()) return;
    int digit = M2MARDigit();

    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (M2Comp()) {
            SetTrigger(CARRY_IN_TRIGGER, ON);
        }
        if (TestTrigger(RE_COMP_TRIGGER)) {
            // Recomplement starts again with the low-order index register digit
            SetTrigger(CARRY_IN_TRIGGER, ON);
            M2SetComp(OFF);
            SetTrigger(FIELD_MK_2_TRIGGER, OFF);
            SetTrigger(P_COMP_TRIGGER, ON);
            M2SetIndexMAR();
            M2CopyReg(&mars[PR2_MAR], &mar);
            if (!M2Fetch()) return;
            digit = M2MARDigit();
        } else if (digit & FLAG_MASK) {     // negative index register
            M2FlipComp();
            SetTrigger(CARRY_IN_TRIGGER, M2Comp());
            M2FlipTrigger(HP_TRIGGER);
        }
    } else {
        M2IncrMQ();
        if ((opCode == BXM_OPCODE) || (opCode == BCXM_OPCODE)) {
            if (mqr.digit.value & 0x4) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);    // immediate Q field is always 5 digits
            }
        } else if (TestTrigger(FL_1_TRIGGER)) {
            SetTrigger(FIELD_MK_1_TRIGGER, ON);
        }
        if (digit & FLAG_MASK) {
            SetTrigger(FIELD_MK_2_TRIGGER, ON);        // end of the index register
        }
    }
    if (TestTrigger(FIELD_MK_1_TRIGGER)) {
        M2ResetDREven();
        M2SetDREven(0);
        nextCycle = 0;
    }

    digit = M2AddDigits(digit);
    if (digit & DIGIT_MASK) {
        SetTrigger(EZ_TRIGGER, OFF);
        if (!TestTrigger(RE_COMP_TRIGGER)) {
            SetTrigger(X_SIG_DIGIT_TRIGGER, ON);
        }
    }
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    M2DecrReg(&mars[PR2_MAR], 1);
    if (TestTrigger(FIELD_MK_2_TRIGGER) || (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER) && !TestTrigger(HP_TRIGGER))) {
        digit |= FLAG_MASK;
    }
    if (!M2Store(digit)) return;

    if (TestTrigger(FIELD_MK_2_TRIGGER)) {
        if (!TestTrigger(FIELD_MK_1_TRIGGER)) {
            SetTrigger(ARITH_CHK_TRIGGER, ON);
        }
        if (M2Comp() && !TestTrigger(CARRY_OUT_TRIGGER)) {
            SetTrigger(RE_COMP_TRIGGER, ON);
            SetTrigger(FIRST_CYCLE_TRIGGER, ON);
            M2FlipTrigger(HP_TRIGGER);
        }
        if (M2Comp() ? TestTrigger(CARRY_OUT_TRIGGER) : TRUE) {
            if ((opCode == BX_OPCODE) || (opCode == BXM_OPCODE) ||
                !(TestTrigger(EZ_TRIGGER) || (TestTrigger(CARRY_OUT_TRIGGER) && !M2Comp()) ||
                  (TestTrigger(X_SIG_DIGIT_TRIGGER) && TestTrigger(RE_COMP_TRIGGER)))) {
                SetTrigger(BRCH_TRIGGER, ON);
            }
            M2EnterICycle();
            return;
        }
    }
    if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// Branch and Load/Store Index Register E-2 (BLX, BLXM, BSX)
static void M2StepE2LoadStoreIndex(void) {
    int digit = 0;
    int nextCycle = 0;

    if (opCode == BSX_OPCODE) {
        M2CopyReg(&mar, &mars[OR1_MAR]);
        M2DecrReg(&mars[OR1_MAR], 1);
    } else {
        if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
            M2SetIndexMAR();
            M2CopyReg(&mars[PR2_MAR], &mar);
        } else {
            M2CopyReg(&mar, &mars[PR2_MAR]);
        }
        M2DecrReg(&mars[PR2_MAR], 1);
    }
    if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
        SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
        digit = M2GetDROdd();
    } else {
        digit = M2ShiftDREvenOdd();
        nextCycle = E1_CYCLE_MODEL_2;
    }
    if (!M2Fetch()) return;
    if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        if (!M2Store(TestTrigger(FL_1_TRIGGER) ? (digit | FLAG_MASK) : digit)) return;  // sign
    } else {
        M2IncrMQ();
        if (mqr.digit.value & 0x4) {
            if (!M2Store(digit | FLAG_MASK)) return;     // high-order digit flag
        } else {
            if (!M2StoreNoFlag(digit)) return;
        }
    }
    if (mqr.digit.value & 0x4) {                        // five digit address field
        SetTrigger(FIELD_MK_1_TRIGGER, ON);
        SetTrigger(BRCH_TRIGGER, ON);
        M2EnterICycle();
    } else if (nextCycle != 0) {
        cycle = nextCycle;
    }
}

// ---------------------------------  Model 2 input/output  ---------------------------------

// Input/output E-2:  one character per cycle via OR2
static void M2StepE2IO(void) {
    char chr = 0;
    int value = 0;
    int digit = 0;
    int zone = 0;
    int numeric = 0;
    bool cardIO = (ioType == LOAD_IO) || (ioType == DNCD_IO) || (ioType == RNCD_IO) || (ioType == RACD_IO) ||
                  (ioType == WNCD_IO) || (ioType == WACD_IO);

    if ((ioState == RUNNING_IO_STATE) || ((ioState == ABORTED_IO_STATE) && cardIO)) {

        switch (ioType) {

            case SPTY_IO:
            case RCTY_IO:
            case TBTY_IO:
                EndIOInstruction();
                break;

            case INSERT_IO:
            case RNTY_IO:
                chr = ReadTYChar();
                if (chr < 32) break;
                value = numericTYDigits[((int)chr & 0x7f) - 32];
                if (value == -1) {
                    (void)printf("Invalid numeric character: 0x%02x\n", chr);
                    SetTrigger(RD_CHK_TRIGGER, ON);
                    value = 0;
                } else if (value == -2) {           // release/start
                    EndIOInstruction();
                    runState = RUNNING_STATE;
                    SetTrigger(INSERT_TRIGGER, OFF);
                    SetTrigger(INSERT_2_TRIGGER, OFF);
                    SetTrigger(STOP_TRIGGER, ON);
                    break;
                } else if (value == -3) {
                    break;
                }
                SetTrigger(IO_FLAG_TRIGGER, (value & FLAG_MASK) != 0);
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                if (!M2Store(value)) break;
                M2IncrReg(&mars[OR2_MAR], 1);
                if ((ioType == INSERT_IO) && (mar.value == 99)) {
                    EndIOInstruction();
                    runState = SINGLE_INSTRUCTION_STATE;
                    SetTrigger(INSERT_TRIGGER, OFF);
                    SetTrigger(INSERT_2_TRIGGER, OFF);
                }
                break;

            case RATY_IO:
                chr = ReadTYChar();
                if (chr < 32) break;
                value = alphamericTYDigits[((int)chr & 0x7f) - 32];
                if (value == -1) {
                    (void)printf("Invalid alphameric character: 0x%02x\n", chr);
                    SetTrigger(RD_CHK_TRIGGER, ON);
                    value = 0;
                } else if (value == -2) {           // release/start
                    EndIOInstruction();
                    runState = RUNNING_STATE;
                    SetTrigger(STOP_TRIGGER, ON);
                    break;
                } else if (value == -3) {
                    break;
                }
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                zone = (value >> 8) & DIGIT_MASK;
                numeric = value & DIGIT_MASK;
                if (M2MAREven()) {                  // even address:  digits reversed, MBR-E check
                    if (!M2StorePairNoFlags(numeric | 0x8, zone)) break;
                    SetTrigger(MBR_E_CHK_TRIGGER, ON);
                } else {
                    if (!M2StorePairNoFlags(zone, numeric)) break;
                }
                M2IncrReg(&mars[OR2_MAR], 2);
                break;

            case LOAD_IO:
            case RNCD_IO:
                SetTrigger(RDR_FEED_TRIGGER, OFF);
                chr = ReadCDChar();
                if (chr < 32) break;
                value = numericCDDigits[((int)chr & 0x7f) - 32];
                if (value < 0) {
                    (void)printf("Invalid numeric character: 0x%02x\n", chr);
                    SetTrigger(RD_CHK_TRIGGER, ON);
                    value = 0;
                }
                SetTrigger(IO_FLAG_TRIGGER, (value & FLAG_MASK) != 0);
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                if (!M2Store(value)) break;
                M2IncrReg(&mars[OR2_MAR], 1);
                if (++ioCounter == NUM_CARD_POS) {
                    EndIOInstruction();
                    if (ioType == LOAD_IO) {
                        runState = RUNNING_STATE;
                        SetTrigger(INSERT_TRIGGER, OFF);
                        SetTrigger(INSERT_2_TRIGGER, OFF);
                    }
                    if (readerLastCard) {
                        SetTrigger(LAST_CARD_TRIGGER, ON);
                    }
                }
                break;

            case RACD_IO:
                SetTrigger(RDR_FEED_TRIGGER, OFF);
                chr = ReadCDChar();
                if (chr < 32) break;
                value = alphamericCDDigits[((int)chr & 0x7f) - 32];
                if (value < 0) {
                    (void)printf("Invalid alphameric character: 0x%02x\n", chr);
                    SetTrigger(RD_CHK_TRIGGER, ON);
                    value = 0;
                }
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                zone = (value >> 8) & DIGIT_MASK;
                numeric = value & DIGIT_MASK;
                if (M2MAREven()) {                  // even address:  digits reversed, MBR-E check
                    if (!M2StorePairNoFlags(numeric | 0x8, zone)) break;
                    SetTrigger(MBR_E_CHK_TRIGGER, ON);
                } else {
                    if (!M2StorePairNoFlags(zone, numeric)) break;
                }
                M2IncrReg(&mars[OR2_MAR], 2);
                if (++ioCounter == NUM_CARD_POS) {
                    EndIOInstruction();
                    if (readerLastCard) {
                        SetTrigger(LAST_CARD_TRIGGER, ON);
                    }
                }
                break;

            case DNTY_IO:
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                M2IncrReg(&mars[OR2_MAR], 1);
                chr = dumpTYChars[M2MARDigit()];
                if (chr == 0) {
                    WriteTYChar(PROTOCOL_INVALID_CHARACTER);
                    SetTrigger(WR_CHK_TRIGGER, ON);
                } else {
                    WriteTYChar(chr);
                }
                if ((mars[OR2_MAR].value % 20000) == 0) {   // end of module
                    EndIOInstruction();
                    SetTrigger(MEM_OFLOW_TRIGGER, ON);
                }
                break;

            case WNTY_IO:
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                M2IncrReg(&mars[OR2_MAR], 1);
                digit = M2MARDigit();
                if ((digit & RECORD_MARK) == RECORD_MARK) {   // record mark (8-2 bits)
                    EndIOInstruction();
                    SetTrigger(REC_MARK_TRIGGER, ON);
                    break;
                }
                chr = numericTYChars[digit];
                if (chr == 0) {
                    WriteTYChar(PROTOCOL_INVALID_CHARACTER);
                    SetTrigger(WR_CHK_TRIGGER, ON);
                } else {
                    WriteTYChar(chr);
                }
                break;

            case WATY_IO:
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                M2IncrReg(&mars[OR2_MAR], 2);
                if (M2MAREven()) {                  // even address:  digits reversed, MBR-E check
                    zone = mbr.digitOdd.value;
                    numeric = mbr.digitEven.value | 0x8;
                    SetTrigger(MBR_E_CHK_TRIGGER, ON);
                } else {
                    zone = mbr.digitEven.value;
                    numeric = mbr.digitOdd.value;
                }
                if ((numeric & RECORD_MARK) == RECORD_MARK) { // record mark (8-2 bits)
                    EndIOInstruction();
                    SetTrigger(REC_MARK_TRIGGER, ON);
                    break;
                }
                chr = alphamericTYChars[(zone << 4) | numeric];
                if (chr == 0) {
                    WriteTYChar(PROTOCOL_INVALID_CHARACTER);
                    SetTrigger(WR_CHK_TRIGGER, ON);
                } else {
                    WriteTYChar(chr);
                }
                break;

            case DNCD_IO:
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                M2IncrReg(&mars[OR2_MAR], 1);
                SetTrigger(PCH_FEED_TRIGGER, OFF);
                chr = dumpCDChars[M2MARDigit()];
                if (chr == 0) {
                    WriteCDChar(PROTOCOL_INVALID_CHARACTER);
                    SetTrigger(WR_CHK_TRIGGER, ON);
                } else {
                    WriteCDChar(chr);
                }
                if ((mars[OR2_MAR].value % 20000) == 0) {   // end of module
                    SetTrigger(MEM_OFLOW_TRIGGER, ON);
                }
                if (++ioCounter == NUM_CARD_POS) {
                    EndIOInstruction();
                    if (!TestTrigger(MEM_OFLOW_TRIGGER)) {  // continue on the next card
                        BeginIOInstruction(DNCD_IO);
                        if (!punchReady) SetLight(PUNCH_NO_FEED_LIGHT, ON);
                    }
                }
                break;

            case WNCD_IO:
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                M2IncrReg(&mars[OR2_MAR], 1);
                SetTrigger(PCH_FEED_TRIGGER, OFF);
                chr = numericCDChars[M2MARDigit()];
                if (chr == 0) {
                    WriteCDChar(PROTOCOL_INVALID_CHARACTER);
                    SetTrigger(WR_CHK_TRIGGER, ON);
                } else {
                    WriteCDChar(chr);
                }
                if (++ioCounter == NUM_CARD_POS) {
                    EndIOInstruction();
                }
                break;

            case WACD_IO:
                M2CopyReg(&mar, &mars[OR2_MAR]);
                if (!M2Fetch()) break;
                M2IncrReg(&mars[OR2_MAR], 2);
                SetTrigger(PCH_FEED_TRIGGER, OFF);
                if (M2MAREven()) {                  // even address:  digits reversed, MBR-E check
                    zone = mbr.digitOdd.value;
                    numeric = mbr.digitEven.value | 0x8;
                    SetTrigger(MBR_E_CHK_TRIGGER, ON);
                } else {
                    zone = mbr.digitEven.value;
                    numeric = mbr.digitOdd.value;
                }
                chr = alphamericCDChars[(zone << 4) | numeric];
                if (chr == 0) {
                    WriteCDChar(PROTOCOL_INVALID_CHARACTER);
                    SetTrigger(WR_CHK_TRIGGER, ON);
                } else {
                    WriteCDChar(chr);
                }
                if (++ioCounter == NUM_CARD_POS) {
                    EndIOInstruction();
                }
                break;

            default:
                (void)printf("Invalid I/O type: %d\n", ioType);
                runState = CHECK_STOP_STATE;
                return;
        }

    } else if (ioState == ABORTED_IO_STATE) {
        EndIOInstruction();
        SetTrigger(INSERT_TRIGGER, OFF);
        SetTrigger(INSERT_2_TRIGGER, OFF);
    }

    // Stay in E-2 for the next character or end the operation
    cardIO = (ioType == LOAD_IO) || (ioType == DNCD_IO) || (ioType == RNCD_IO) || (ioType == RACD_IO) ||
             (ioType == WNCD_IO) || (ioType == WACD_IO);
    if ((ioState == RUNNING_IO_STATE) || ((ioState == ABORTED_IO_STATE) && cardIO)) {
        SetTrigger(RSP_GATE_TRIGGER, OFF);
        SetTrigger(IO_HOLD_TRIGGER, ON);
        SetTrigger(IO_SYNC_TRIGGER, OFF);
    } else {
        M2ExitIO();
    }
}

// ---------------------------------  Model 2 I-cycles  ---------------------------------

// I-1:  fetch the op code, the branch address (OR2) replaces IR1 if a branch was taken
static void M2StepICycle1(void) {
    SetTrigger(I_CYCLE_ENTRY_TRIGGER, OFF);
    SetTrigger(STOP_TRIGGER, OFF);
    SetTrigger(IO_EXIT_TRIGGER, OFF);
    if (TestTrigger(BRCH_TRIGGER)) {
        M2CopyRegNoFlags(&mars[IR1_MAR], &mars[OR2_MAR]);
        SetTrigger(BRCH_TRIGGER, OFF);
    }

    M2CopyReg(&mar, &mars[IR1_MAR]);
    if (!M2Fetch()) return;
    if (mar.value & 0x1) {
        (void)printf("Invalid instruction address: %05d\n", mar.value);
        SetTrigger(MAR_CHK_TRIGGER, ON);
        return;
    }

    SetOpR(mbr.digitEven.value, mbr.digitOdd.value);
    opCode = opr.value;
    SetTrigger(P_Q_TRIGGER, ON);            // P address
    SetTrigger(IA_TRIGGER, OFF);
    M2ClearReg(&mars[OR1_MAR]);
    M2ClearReg(&mars[OR2_MAR]);
    M2ClearReg(&mars[OR3_MAR]);
    M2ClearReg(&mars[PR2_MAR]);
    M2ClearReg(&xbr);
    M2ClearXR();
    M2IncrReg(&mars[IR1_MAR], 2);

    if (opCode < 0) {
        opCode = 99;                        // invalid op code (not 8/9 coerced to a valid op code)
    } else if (opCode == 0) {
        (void)printf("Op code 00 stop at %05d\n", mar.value);
        runState = STOPPED_STATE;           // MAR check at E-cycle entry if restarted
    }
    op2 = &opAttributes[opCode];
    cycle = I2_CYCLE_MODEL_2;
}

// I-2:  P2 & P3, Branch Back
static void M2StepICycle2(void) {
    op2Indexable = op2->pIndex && (TestTrigger(IX_BAND_1_TRIGGER) || TestTrigger(IX_BAND_2_TRIGGER));

    if (opCode == BB_OPCODE) {
        if (TestTrigger(SAVE_CTRL_TRIGGER)) {
            SetTrigger(SAVE_CTRL_TRIGGER, OFF);
            M2CopyRegNoFlags(&mars[IR1_MAR], &mars[PR1_MAR]);
        } else if (TestTrigger(BT_BTM_BTFL_TRIGGER)) {
            M2CopyRegNoFlags(&mars[IR1_MAR], &mars[IR2_MAR]);
            M2ClearReg(&mars[IR2_MAR]);
            SetTrigger(BT_BTM_BTFL_TRIGGER, OFF);
        } else {
            (void)printf("Branch Back without a prior Branch and Transmit\n");
            SetTrigger(MAR_CHK_TRIGGER, ON);
            return;
        }
        M2CopyReg(&mar, &mars[IR1_MAR]);
        M2EnterICycle();
        return;
    }

    M2CopyReg(&mar, &mars[IR1_MAR]);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    int odd = M2MBRDigit(FALSE);
    M2SetRegDigit(&mars[OR2_MAR], 4, even & DIGIT_MASK);
    M2SetRegDigit(&mars[OR2_MAR], 3, odd & DIGIT_MASK);
    M2SetRegDigit(&mars[OR3_MAR], 4, even & DIGIT_MASK);
    M2SetRegDigit(&mars[OR3_MAR], 3, odd & DIGIT_MASK);
    M2SetRegDigit(&xbr, 4, even);
    M2SetRegDigit(&xbr, 3, odd);
    if (op2Indexable && (odd & FLAG_MASK)) M2AddXR(4);
    M2IncrReg(&mars[IR1_MAR], 2);
    cycle = I3_CYCLE_MODEL_2;
}

// I-3:  P4 & P5
static void M2StepICycle3(void) {
    M2CopyReg(&mar, &mars[IR1_MAR]);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    int odd = M2MBRDigit(FALSE);
    M2SetRegDigit(&mars[OR2_MAR], 2, even & DIGIT_MASK);
    M2SetRegDigit(&mars[OR2_MAR], 1, odd & DIGIT_MASK);
    M2SetRegDigit(&mars[OR3_MAR], 2, even & DIGIT_MASK);
    M2SetRegDigit(&mars[OR3_MAR], 1, odd & DIGIT_MASK);
    M2SetRegDigit(&xbr, 2, even);
    M2SetRegDigit(&xbr, 1, odd);
    if (op2Indexable) {
        if (even & FLAG_MASK) M2AddXR(2);
        if (odd & FLAG_MASK) M2AddXR(1);
    }
    M2IncrReg(&mars[IR1_MAR], 2);
    cycle = I4_CYCLE_MODEL_2;
}

// I-4:  P6 & Q7 (Q7 is held in DR-even), P indirect address flag
static void M2StepICycle4(void) {
    M2CopyReg(&mar, &mars[IR1_MAR]);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    M2SetRegDigit(&mars[OR2_MAR], 0, even & DIGIT_MASK);
    M2SetRegDigit(&mars[OR3_MAR], 0, even & DIGIT_MASK);
    M2SetRegDigit(&xbr, 0, even);
    M2SetDREven(M2MBRDigit(FALSE));
    M2SetDROdd(0);
    M2ClearReg(&mars[PR1_MAR]);
    if ((even & FLAG_MASK) && op2->pIndirect && TestTrigger(IA_SEL_TRIGGER)) {
        SetTrigger(IA_TRIGGER, ON);
    }
    M2IncrReg(&mars[IR1_MAR], 2);
    M2ContinueAddressing();
}

// I-5:  Q8 & Q9
static void M2StepICycle5(void) {
    M2CopyReg(&mar, &mars[IR1_MAR]);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    int odd = M2MBRDigit(FALSE);

    SetTrigger(P_Q_TRIGGER, OFF);           // Q address
    M2ClearReg(&mars[OR1_MAR]);
    M2ClearReg(&xbr);
    M2ClearXR();
    ClearMQR();
    op2Indexable = (op2->qIndex || op2->indexOp) && (TestTrigger(IX_BAND_1_TRIGGER) || TestTrigger(IX_BAND_2_TRIGGER));

    switch (opCode) {
        case K_OPCODE:
        case DN_OPCODE:
        case RN_OPCODE:
        case RA_OPCODE:
        case WN_OPCODE:
        case WA_OPCODE:
        case BI_OPCODE:
        case BNI_OPCODE:
            M2SetDREven(even);              // device or indicator code
            M2SetDROdd(odd);
            break;

        case BS_OPCODE:
            break;

        case BBT_OPCODE:
        case BMK_OPCODE:
            M2SetRegDigit(&mars[OR1_MAR], 3, even & DIGIT_MASK);
            M2SetRegDigit(&mars[OR1_MAR], 2, odd & DIGIT_MASK);
            M2SetRegDigit(&xbr, 3, even);
            M2SetRegDigit(&xbr, 2, odd);
            break;

        default:
            if (!op2->immediate) {
                int q7 = M2ShiftDREvenOdd();
                M2SetRegDigit(&mars[OR1_MAR], 4, q7 & DIGIT_MASK);
                M2SetRegDigit(&mars[OR1_MAR], 3, even & DIGIT_MASK);
                M2SetRegDigit(&mars[OR1_MAR], 2, odd & DIGIT_MASK);
                M2SetRegDigit(&xbr, 4, q7);
                M2SetRegDigit(&xbr, 3, even);
                M2SetRegDigit(&xbr, 2, odd);
            }
            break;
    }

    if (op2Indexable) {
        if (even & FLAG_MASK) M2AddXR(4);
        if (odd & FLAG_MASK) M2AddXR(2);
    }
    M2IncrReg(&mars[IR1_MAR], 2);
    cycle = I6_CYCLE_MODEL_2;
}

// I-6:  Q10 & Q11, Q indirect address flag, I/O select, BI/BNI/BS/NOP/H decisions
static void M2StepICycle6(void) {
    M2CopyReg(&mar, &mars[IR1_MAR]);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    int odd = M2MBRDigit(FALSE);

    switch (opCode) {
        case K_OPCODE:
        case DN_OPCODE:
        case RN_OPCODE:
        case RA_OPCODE:
        case WN_OPCODE:
        case WA_OPCODE:
            io2Variant = odd & DIGIT_MASK;
            break;

        case BI_OPCODE:
            if (M2TestIndicator(dr.value)) SetTrigger(BRCH_TRIGGER, ON);
            break;

        case BNI_OPCODE:
            if (!M2TestIndicator(dr.value)) SetTrigger(BRCH_TRIGGER, ON);
            break;

        case BS_OPCODE:
            switch (odd & DIGIT_MASK) {
                case 0:                     // indexing off
                case 1:                     // index band 1
                case 2:                     // index band 2
                    SetTrigger(IX_BAND_1_TRIGGER, (odd & 0x1) != 0);
                    SetTrigger(IX_BAND_2_TRIGGER, (odd & 0x2) != 0);
                    break;
                case 8:                     // indirect addressing off
                case 9:                     // indirect addressing on
                    SetTrigger(IA_SEL_TRIGGER, (odd & 0x1) != 0);
                    break;
                default:
                    break;
            }
            SetTrigger(BRCH_TRIGGER, ON);
            break;

        case BTFL_OPCODE:
        case BTAM_OPCODE:
        case BTM_OPCODE:
        case BTA_OPCODE:
        case BT_OPCODE:
            M2CopyReg(&mars[IR2_MAR], &mars[IR1_MAR]);
            M2IncrReg(&mars[IR2_MAR], 2);  // return address
            SetTrigger(BT_BTM_BTFL_TRIGGER, ON);
            // fall through
        default:
            if (op2->immediate) {           // Q address is the Q11 digit
                M2SetRegValue(&mar, mar.value | 0x1);
                M2CopyReg(&mars[OR1_MAR], &mar);
            } else {
                M2SetRegDigit(&mars[OR1_MAR], 1, even & DIGIT_MASK);
                M2SetRegDigit(&mars[OR1_MAR], 0, odd & DIGIT_MASK);
                M2SetRegDigit(&xbr, 1, even);
                M2SetRegDigit(&xbr, 0, odd);
            }
            break;
    }

    if (op2Indexable && (even & FLAG_MASK)) M2AddXR(1);
    if ((odd & FLAG_MASK) && op2->qIndirect && TestTrigger(IA_SEL_TRIGGER)) {
        SetTrigger(IA_TRIGGER, ON);
    }
    M2IncrReg(&mars[IR1_MAR], 2);
    M2ContinueAddressing();
}

// IX:  add the index register to the P or Q address in XBR, one digit per cycle (MQ counts digits)
static void M2StepIndexing(void) {
    if (TestTrigger(IX_ENT_TRIGGER)) {
        SetTrigger(IX_ENT_TRIGGER, OFF);    // MAR was set by M2EnterIndexing
        if (!M2Fetch()) return;
        M2SetDROdd(M2MARDigit());
        M2SetComp(TestTrigger(FL_1_TRIGGER));               // index register sign
        SetTrigger(CARRY_IN_TRIGGER, TestTrigger(FL_1_TRIGGER));
    } else {
        M2CopyReg(&mar, &mars[PR2_MAR]);
        if (!M2Fetch()) return;
        M2SetDROdd(M2MARDigit());
        M2IncrMQ();                         // digit counter
    }

    int pos = mqr.digit.value;
    int sum = M2AddDigits(M2GetRegDigit(&xbr, pos));
    SetTrigger(CARRY_IN_TRIGGER, TestTrigger(CARRY_OUT_TRIGGER));
    M2SetRegDigit(&xbr, pos, sum);

    if (pos < 4) {
        M2CopyReg(&mars[PR2_MAR], &mar);
        M2DecrReg(&mars[PR2_MAR], 1);
    } else {
        // The index register sign must not carry into the E-cycles:  an indexed address is computed without
        // changing the operation (A26-5781-2 "Effective Address Computation")
        M2SetComp(OFF);
        SetTrigger(CARRY_IN_TRIGGER, OFF);
        SetTrigger(CARRY_OUT_TRIGGER, OFF);
        M2CopyRegNoFlags(&mar, &xbr);
        if (TestTrigger(P_Q_TRIGGER)) {
            M2CopyReg(&mars[OR2_MAR], &mar);
            M2CopyReg(&mars[OR3_MAR], &mar);
        } else {
            M2CopyReg(&mars[OR1_MAR], &mar);
        }
        if (TestTrigger(IA_TRIGGER)) {
            M2EnterIndirecting();
        } else {
            M2ExitAddressing();
        }
    }
}

// Set OR2/OR3 (P) or OR1 (Q) from XBR
static void M2SetAddressFromXBR(void) {
    if (TestTrigger(P_Q_TRIGGER)) {
        M2CopyRegNoFlags(&mars[OR2_MAR], &xbr);
        M2CopyRegNoFlags(&mars[OR3_MAR], &xbr);
    } else {
        M2CopyRegNoFlags(&mars[OR1_MAR], &xbr);
    }
}

// IA-1:  units and tens digits of the indirect address
static void M2StepIndirecting1(void) {
    SetTrigger(IA_ENT_TRIGGER, OFF);
    M2ClearXR();
    M2CopyReg(&mar, &mars[TestTrigger(P_Q_TRIGGER) ? OR2_MAR : OR1_MAR]);
    M2CopyReg(&mars[PR2_MAR], &mar);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    if (!M2MAREven()) {
        int odd = M2MBRDigit(FALSE);
        M2SetRegDigit(&xbr, 0, odd);
        M2SetRegDigit(&xbr, 1, even);
        SetTrigger(IA_TRIGGER, (odd & FLAG_MASK) != 0);
        if (op2Indexable && (even & FLAG_MASK)) M2AddXR(1);
    } else {
        M2SetRegDigit(&xbr, 0, even);
        SetTrigger(IA_TRIGGER, (even & FLAG_MASK) != 0);
    }
    M2SetAddressFromXBR();
    M2DecrReg(&mars[PR2_MAR], 2);
    cycle = IA2_CYCLE_MODEL_2;
}

// IA-2:  next two digits of the indirect address
static void M2StepIndirecting2(void) {
    M2CopyReg(&mar, &mars[PR2_MAR]);
    if (!M2Fetch()) return;
    int even = M2MBRDigit(TRUE);
    int odd = M2MBRDigit(FALSE);
    if (!M2MAREven()) {
        M2SetRegDigit(&xbr, 2, odd);
        M2SetRegDigit(&xbr, 3, even);
        if (op2Indexable) {
            if (odd & FLAG_MASK) M2AddXR(2);
            if (even & FLAG_MASK) M2AddXR(4);
        }
    } else {
        M2SetRegDigit(&xbr, 1, odd);
        M2SetRegDigit(&xbr, 2, even);
        if (op2Indexable) {
            if (odd & FLAG_MASK) M2AddXR(1);
            if (even & FLAG_MASK) M2AddXR(2);
        }
    }
    M2SetAddressFromXBR();
    M2DecrReg(&mars[PR2_MAR], 2);
    cycle = IA3_CYCLE_MODEL_2;
}

// IA-3:  high-order digit(s) of the indirect address
static void M2StepIndirecting3(void) {
    M2CopyReg(&mar, &mars[PR2_MAR]);
    if (!M2Fetch()) return;
    int odd = M2MBRDigit(FALSE);
    if (!M2MAREven()) {
        M2SetRegDigit(&xbr, 4, odd);
    } else {
        int even = M2MBRDigit(TRUE);
        M2SetRegDigit(&xbr, 3, odd);
        M2SetRegDigit(&xbr, 4, even);
        if (op2Indexable && (odd & FLAG_MASK)) M2AddXR(4);
    }
    M2SetAddressFromXBR();
    M2CopyRegNoFlags(&mar, &xbr);
    M2ContinueAddressing();
}

// ---------------------------------  Model 2 E-cycles  ---------------------------------

// E-1:  process data at the OR1 (Q) address
static void M2StepECycle1(void) {
    int digit = 0;
    bool even = FALSE;

    switch (opCode) {
        case FADD_OPCODE:
        case FSUB_OPCODE:
        case FMUL_OPCODE:
        case FSL_OPCODE:
        case FDIV_OPCODE:
        case LDM_OPCODE:
        case DM_OPCODE:
        case LD_OPCODE:
        case D_OPCODE:
        case BSX_OPCODE:
            break;                          // fetch done by the sub-operation

        default:
            M2CopyReg(&mar, &mars[OR1_MAR]);
            if (!M2Fetch()) return;
            even = M2MAREven();
            break;
    }

    switch (opCode) {
        case FADD_OPCODE:
        case FSUB_OPCODE:
            if (TestTrigger(EXP_ADD_TRIGGER)) {
                M2StepE1FPExponentAdd();
            } else if (TestTrigger(SCAN_MODE_TRIGGER)) {
                if (TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
                    M2StepE1FPScanZero();
                } else if (TestTrigger(SCAN_Q_TRIGGER)) {
                    M2StepE1FPScanQ();
                } else {
                    M2StepE1FPScanP();
                }
            } else if (TestTrigger(EXP_XMIT_TRIGGER)) {
                M2StepE1FPExponentTransmit();
            } else if (TestTrigger(RESULT_XMIT_TRIGGER)) {
                M2StepE1FPResultTransmit();
            } else if (TestTrigger(SHIFT_MODE_TRIGGER)) {
                if (TestTrigger(HI_ORDER_ZERO_TRIGGER) && !TestTrigger(NORM_SHIFT_R_TRIGGER)) {
                    M2StepE1FPShiftLeft();
                } else {
                    M2StepE1FPShiftRight();
                }
            } else if (TestTrigger(FRAC_ADD_MODE_TRIGGER)) {
                M2StepE1FPFractionAdd();
            } else if (TestTrigger(EXP_MODIFY_TRIGGER)) {
                M2StepE1FPExponentModify();
            } else {
                M2Panic("FADD/FSUB invalid E-1 mode");
            }
            break;

        case FMUL_OPCODE:
            if (TestTrigger(EXP_ADD_TRIGGER)) {
                M2StepE1FPExponentAdd();
            } else if (TestTrigger(FMUL_MODE_TRIGGER)) {
                M2StepE1Multiply();
            } else if (TestTrigger(EXP_MODIFY_TRIGGER)) {
                M2StepE1FPExponentModify();
            } else if (TestTrigger(RESULT_XMIT_TRIGGER)) {
                M2StepE1FPResultTransmit();
            } else {
                M2Panic("FMUL invalid E-1 mode");
            }
            break;

        case FSL_OPCODE:
            if (TestTrigger(SCAN_MODE_TRIGGER)) {
                M2StepE1FPScan05();
            } else if (TestTrigger(SHIFT_MODE_TRIGGER)) {
                M2StepE1FPShift05();
            } else {
                M2Panic("FSL invalid E-1 mode");
            }
            cycle = E2_CYCLE_MODEL_2;
            break;

        case FSR_OPCODE:
            M2StepE1FPShift08();
            break;

        case FDIV_OPCODE:
            if (TestTrigger(EXP_ADD_TRIGGER)) {
                M2StepE1FPExponentAdd();
            } else if (TestTrigger(FRAC_COMPARE_MODE_TRIGGER)) {
                M2StepE1FPFractionAdd();
            } else if (TestTrigger(FALSE_XMIT_TRIGGER)) {
                M2StepE1FPFalseTransmit();
            } else if (TestTrigger(LD_TRIGGER)) {
                M2StepE1LoadDividend();
            } else if (TestTrigger(FDIV_TRIGGER)) {
                M2StepE1Divide();
            } else if (TestTrigger(EXP_MODIFY_TRIGGER)) {
                M2StepE1FPExponentModify();
            } else if (TestTrigger(RESULT_XMIT_TRIGGER)) {
                M2StepE1FPResultTransmit();
            } else {
                M2Panic("FDIV invalid E-1 mode");
            }
            break;

        case TFL_OPCODE:
        case TDM_OPCODE:
        case TFM_OPCODE:
        case TD_OPCODE:
        case TF_OPCODE:
        case BLX_OPCODE:
        case BLXM_OPCODE:
        case MA_OPCODE:
            if (TestTrigger(EXMIT_ENT_TRIGGER)) {
                M2EnterTransmit();
            }
            // fall through
        case BTFL_OPCODE:
        case BTAM_OPCODE:
        case BTM_OPCODE:
        case BTA_OPCODE:
        case BT_OPCODE:
            M2SetDREven(M2MBRDigit(TRUE));
            if (even) {
                M2DecrReg(&mars[OR1_MAR], 1);
            } else {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
                M2SetDROdd(M2MBRDigit(FALSE));
                M2DecrReg(&mars[OR1_MAR], 2);
            }
            cycle = E2_CYCLE_MODEL_2;
            break;

        case AM_OPCODE:
        case SM_OPCODE:
        case CM_OPCODE:
        case A_OPCODE:
        case S_OPCODE:
        case C_OPCODE:
        case BX_OPCODE:
        case BXM_OPCODE:
        case BCX_OPCODE:
        case BCXM_OPCODE:
            digit = M2MBRDigit(even);
            if (TestTrigger(ADD_ENT_TRIGGER)) {
                M2EnterAdd();
                SetTrigger(ADD_ENT_TRIGGER, OFF);
            }
            if (TestTrigger(FIRST_CYCLE_TRIGGER) && TestTrigger(ADD_MODE_TRIGGER) && !TestTrigger(RE_COMP_TRIGGER)) {
                if (digit & FLAG_MASK) {    // negative Q field
                    M2FlipComp();
                    SetTrigger(CARRY_IN_TRIGGER, M2Comp());
                }
            }
            M2ResetDROdd();
            M2SetDREven(M2MBRDigit(TRUE));
            if (even) {
                M2DecrReg(&mars[OR1_MAR], 1);
            } else {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
                M2SetDROdd(digit);
                M2DecrReg(&mars[OR1_MAR], 2);
            }
            cycle = E2_CYCLE_MODEL_2;
            break;

        case MM_OPCODE:
        case M_OPCODE:
        case OTD_OPCODE:
            M2StepE1Multiply();
            break;

        case LDM_OPCODE:
        case LD_OPCODE:
            M2StepE1LoadDividend();
            break;

        case DM_OPCODE:
        case D_OPCODE:
        case DTO_OPCODE:
            M2StepE1Divide();
            break;

        case TRNM_OPCODE:
        case TR_OPCODE:
            if (TestTrigger(E_CYCLE_ENTRY_TRIGGER)) {
                M2EnterTransmit();
            }
            M2SetDREven(M2MBRDigit(FALSE));
            if (!even) {
                M2IncrReg(&mars[OR1_MAR], 1);
            } else {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
                M2SetDROdd(M2MBRDigit(TRUE));
                M2IncrReg(&mars[OR1_MAR], 2);
            }
            cycle = E2_CYCLE_MODEL_2;
            break;

        case BD_OPCODE:
            if (M2MBRDigit(even) & DIGIT_MASK) SetTrigger(BRCH_TRIGGER, ON);
            M2EnterICycle();
            break;

        case BNF_OPCODE:
            if (!(M2MBRDigit(even) & FLAG_MASK)) SetTrigger(BRCH_TRIGGER, ON);
            M2EnterICycle();
            break;

        case BNR_OPCODE:
            if ((M2MBRDigit(even) & RECORD_MARK) != RECORD_MARK) {
                SetTrigger(REC_MARK_TRIGGER, ON);
                SetTrigger(BRCH_TRIGGER, ON);
            }
            M2EnterICycle();
            break;

        case BNG_OPCODE:
            if ((M2MBRDigit(even) & DIGIT_MASK) != GROUP_MARK) SetTrigger(BRCH_TRIGGER, ON);
            M2EnterICycle();
            break;

        case BSX_OPCODE:
            if (TestTrigger(E_CYCLE_ENTRY_TRIGGER)) {
                M2EnterTransmit();
            }
            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                M2SetIndexMAR();
                M2CopyReg(&mars[PR2_MAR], &mar);
            } else {
                M2CopyReg(&mar, &mars[PR2_MAR]);
            }
            if (!M2Fetch()) return;
            M2SetDREven(M2MBRDigit(TRUE));
            if (M2MAREven()) {
                M2DecrReg(&mars[PR2_MAR], 1);
            } else {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
                M2SetDROdd(M2MBRDigit(FALSE));
                M2DecrReg(&mars[PR2_MAR], 2);
            }
            cycle = E2_CYCLE_MODEL_2;
            break;

        case MF_OPCODE:
            digit = M2MBRDigit(even);
            if (digit & FLAG_MASK) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                if (!M2Store(digit & DIGIT_MASK)) return;
            }
            M2DecrReg(&mars[OR1_MAR], 1);
            cycle = E2_CYCLE_MODEL_2;
            break;

        case TNS_OPCODE:
            digit = M2MBRDigit(even);
            if ((digit & FLAG_MASK) && !TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                if (!M2Store(dr.digit01.value | FLAG_MASK)) return;
                M2DecrReg(&mars[OR1_MAR], 1);
                M2EnterICycle();
            } else {
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                if (!M2Store(M2GetDROdd())) return;
                M2DecrReg(&mars[OR1_MAR], 1);
                cycle = E2_CYCLE_MODEL_2;
            }
            break;

        case TNF_OPCODE:
            digit = M2MBRDigit(even);
            M2SetDROdd(digit);
            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                SetTrigger(FIELD_MK_1_TRIGGER, OFF);
                if (digit & FLAG_MASK) SetTrigger(FIELD_MK_2_TRIGGER, ON);
            } else {
                SetTrigger(FIELD_MK_2_TRIGGER, OFF);
                if (digit & FLAG_MASK) SetTrigger(FIELD_MK_1_TRIGGER, ON);
            }
            M2DecrReg(&mars[OR1_MAR], 1);
            cycle = E2_CYCLE_MODEL_2;
            break;

        case BBT_OPCODE:
            digit = M2MBRDigit(even);
            if (M2GetDREven() & digit & FLAG_DIGIT_MASK) SetTrigger(BRCH_TRIGGER, ON);
            M2EnterICycle();
            break;

        case BMK_OPCODE:
            digit = M2MBRDigit(even);
            if (((M2GetDREven() & DIGIT_MASK) == (digit & DIGIT_MASK)) &&
                (!TestTrigger(FL_2_TRIGGER) || (digit & FLAG_MASK))) {
                SetTrigger(BRCH_TRIGGER, ON);
            }
            M2EnterICycle();
            break;

        case ORF_OPCODE:
        case ANDF_OPCODE:
        case CPFL_OPCODE:
        case EORF_OPCODE:
            digit = M2MBRDigit(even);
            M2SetDREven(digit);
            M2SetDROdd(0);
            if (digit & FLAG_MASK) SetTrigger(FIELD_MK_1_TRIGGER, ON);
            M2DecrReg(&mars[OR1_MAR], 1);
            cycle = E2_CYCLE_MODEL_2;
            break;

        default:
            M2Panic("E-1 op code not implemented");
            break;
    }

    SetTrigger(E_CYCLE_ENTRY_TRIGGER, OFF);
}

// E-2:  process data at the OR2 (P) address
static void M2StepECycle2(void) {
    int digit = 0;
    int nextCycle = 0;
    bool even = FALSE;

    // Input/output and INSERT/LOAD (no E-cycle entry)
    if ((opCode == K_OPCODE) || (opCode == DN_OPCODE) || (opCode == RN_OPCODE) || (opCode == RA_OPCODE) ||
        (opCode == WN_OPCODE) || (opCode == WA_OPCODE) || TestTrigger(INSERT_TRIGGER)) {
        M2StepE2IO();
        return;
    }

    switch (opCode) {
        case FADD_OPCODE:
        case FSUB_OPCODE:
        case FMUL_OPCODE:
        case FSL_OPCODE:
        case FDIV_OPCODE:
        case MM_OPCODE:
        case LDM_OPCODE:
        case DM_OPCODE:
        case M_OPCODE:
        case LD_OPCODE:
        case D_OPCODE:
        case BX_OPCODE:
        case BXM_OPCODE:
        case BCX_OPCODE:
        case BCXM_OPCODE:
        case BLX_OPCODE:
        case BLXM_OPCODE:
        case BSX_OPCODE:
        case OTD_OPCODE:
        case DTO_OPCODE:
            break;                          // fetch done by the sub-operation

        default:
            M2CopyReg(&mar, &mars[OR2_MAR]);
            if (!M2Fetch()) return;
            even = M2MAREven();
            break;
    }

    if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
        SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
        SetTrigger(FIRST_CYCLE_DLYD_TRIGGER, ON);
    } else if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
        SetTrigger(FIRST_CYCLE_DLYD_TRIGGER, OFF);
    }

    switch (opCode) {
        case FADD_OPCODE:
        case FSUB_OPCODE:
            if (TestTrigger(EXP_ADD_TRIGGER)) {
                M2StepE2FPExponentAdd();
            } else if (TestTrigger(SCAN_MODE_TRIGGER)) {
                if (TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
                    M2StepE2FPScanZero();
                } else if (TestTrigger(SCAN_Q_TRIGGER)) {
                    M2StepE2FPScanQ();
                } else {
                    M2StepE2FPScanP();
                }
            } else if (TestTrigger(EXP_XMIT_TRIGGER)) {
                M2StepE2FPExponentTransmit();
            } else if (TestTrigger(RESULT_XMIT_TRIGGER)) {
                M2StepE2FPResultTransmit();
            } else if (TestTrigger(SHIFT_MODE_TRIGGER)) {
                if (TestTrigger(NORM_SHIFT_R_TRIGGER)) {
                    M2StepE2FPShiftRightNormalize();
                } else if (TestTrigger(HI_ORDER_ZERO_TRIGGER)) {
                    M2StepE2FPShiftLeftNormalize();
                } else {
                    M2StepE2FPShiftRightP();
                }
            } else if (TestTrigger(FRAC_ADD_MODE_TRIGGER)) {
                M2StepE2FPFractionAdd();
            } else if (TestTrigger(EXP_MODIFY_TRIGGER)) {
                M2StepE2FPExponentModify();
            } else if (TestTrigger(DIG_FORCE_MODE_TRIGGER)) {
                M2StepE2FPDigitForce();
            } else {
                M2Panic("FADD/FSUB invalid E-2 mode");
            }
            break;

        case FMUL_OPCODE:
            if (TestTrigger(EXP_ADD_TRIGGER)) {
                M2StepE2FPExponentAdd();
            } else if (TestTrigger(FMUL_MODE_TRIGGER)) {
                M2StepE2Multiply();
            } else if (TestTrigger(EXP_MODIFY_TRIGGER)) {
                M2StepE2FPExponentModify();
            } else if (TestTrigger(RESULT_XMIT_TRIGGER)) {
                M2StepE2FPResultTransmit();
            } else if (TestTrigger(DIG_FORCE_MODE_TRIGGER)) {
                M2StepE2FPDigitForce();
            } else {
                M2Panic("FMUL invalid E-2 mode");
            }
            break;

        case FSL_OPCODE:
            if (TestTrigger(SCAN_MODE_TRIGGER)) {
                M2StepE2FPScan05();
            } else if (TestTrigger(SHIFT_MODE_TRIGGER)) {
                M2StepE2FPShift05();
            } else {
                M2Panic("FSL invalid E-2 mode");
            }
            break;

        case FSR_OPCODE:
            M2StepE2FPShift08(even);
            break;

        case FDIV_OPCODE:
            if (TestTrigger(EXP_ADD_TRIGGER)) {
                M2StepE2FPExponentAdd();
            } else if (TestTrigger(FRAC_COMPARE_MODE_TRIGGER)) {
                M2StepE2FPFractionAdd();
            } else if (TestTrigger(FALSE_XMIT_TRIGGER)) {
                M2StepE2FPFalseTransmit();
            } else if (TestTrigger(LD_TRIGGER)) {
                M2StepE2LoadDividend();
            } else if (TestTrigger(FDIV_TRIGGER)) {
                M2StepE2Divide();
            } else if (TestTrigger(EXP_MODIFY_TRIGGER)) {
                M2StepE2FPExponentModify();
            } else if (TestTrigger(RESULT_XMIT_TRIGGER)) {
                M2StepE2FPResultTransmit();
            } else if (TestTrigger(DIG_FORCE_MODE_TRIGGER)) {
                M2StepE2FPDigitForce();
            } else {
                M2Panic("FDIV invalid E-2 mode");
            }
            break;

        case TDM_OPCODE:
        case TD_OPCODE:
            if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
                digit = M2GetDROdd();
            } else {
                digit = M2ShiftDREvenOdd();
            }
            if (!M2Store(digit)) return;
            M2DecrReg(&mars[OR2_MAR], 1);
            M2EnterICycle();
            break;

        case BTFL_OPCODE:
        case BTAM_OPCODE:
        case BTM_OPCODE:
        case BTA_OPCODE:
        case BT_OPCODE:
            if (!TestTrigger(EXMIT_MODE_TRIGGER)) {     // first E-2 cycle only
                M2CopyReg(&mars[IR1_MAR], &mars[OR2_MAR]);   // branch address
                M2DecrReg(&mars[OR2_MAR], 1);                // transmit destination
                M2EnterTransmit();
                cycle = E1_CYCLE_MODEL_2;
                break;
            }
            // fall through
        case TFL_OPCODE:
        case TFM_OPCODE:
        case TF_OPCODE:
            if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
                digit = M2GetDROdd();
            } else {
                digit = M2ShiftDREvenOdd();
                nextCycle = E1_CYCLE_MODEL_2;
            }
            if (!M2Store(digit)) return;
            M2DecrReg(&mars[OR2_MAR], 1);

            if ((((opCode == TFL_OPCODE) || (opCode == BTFL_OPCODE)) && (mqr.digit.value < 3)) ||
                (((opCode == BTAM_OPCODE) || (opCode == BTA_OPCODE)) && (mqr.digit.value < 4))) {
                M2IncrMQ();                 // minimum field length
                if (nextCycle != 0) cycle = nextCycle;
            } else if (TestTrigger(FL_1_TRIGGER) && !TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                M2EnterICycle();
            } else if (nextCycle != 0) {
                cycle = nextCycle;
            }
            break;

        case AM_OPCODE:
        case SM_OPCODE:
        case A_OPCODE:
        case S_OPCODE:
            M2StepE2Addition(FALSE, even);
            break;

        case CM_OPCODE:
        case C_OPCODE:
            M2StepE2Addition(TRUE, even);
            break;

        case MM_OPCODE:
        case M_OPCODE:
        case OTD_OPCODE:
            M2StepE2Multiply();
            break;

        case LDM_OPCODE:
        case LD_OPCODE:
            M2StepE2LoadDividend();
            break;

        case DM_OPCODE:
        case D_OPCODE:
        case DTO_OPCODE:
            M2StepE2Divide();
            break;

        case TRNM_OPCODE:
        case TR_OPCODE:
            if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
                digit = M2GetDROdd();
            } else {
                digit = M2ShiftDREvenOdd();
                nextCycle = E1_CYCLE_MODEL_2;
            }
            if ((digit & RECORD_MARK) == RECORD_MARK) {
                SetTrigger(REC_MARK_TRIGGER, ON);
                if (opCode == TR_OPCODE) {          // record mark stored by TR only
                    if (!M2Store(digit)) return;
                    M2IncrReg(&mars[OR2_MAR], 1);
                }
                M2EnterICycle();
            } else {
                if (!M2Store(digit)) return;
                M2IncrReg(&mars[OR2_MAR], 1);
                if (nextCycle != 0) cycle = nextCycle;
            }
            break;

        case SF_OPCODE:
            if (!M2Store(M2MBRDigit(even) | FLAG_MASK)) return;
            M2EnterICycle();
            break;

        case CF_OPCODE:
            if (!M2Store(M2MBRDigit(even) & DIGIT_MASK)) return;
            M2EnterICycle();
            break;

        case BX_OPCODE:
        case BXM_OPCODE:
        case BCX_OPCODE:
        case BCXM_OPCODE:
            M2StepE2ModifyIndex();
            break;

        case BLX_OPCODE:
        case BLXM_OPCODE:
        case BSX_OPCODE:
            M2StepE2LoadStoreIndex();
            break;

        case MA_OPCODE:
            if (TestTrigger(TWO_DIG_CTRL_TRIGGER)) {
                SetTrigger(TWO_DIG_CTRL_TRIGGER, OFF);
                digit = M2GetDROdd();
            } else {
                digit = M2ShiftDREvenOdd();
                nextCycle = E1_CYCLE_MODEL_2;
            }
            if (!M2StoreNoFlag(digit)) return;
            M2DecrReg(&mars[OR2_MAR], 1);
            if (mqr.digit.value < 4) {      // five digit address field
                M2IncrMQ();
                if (nextCycle != 0) cycle = nextCycle;
            } else {
                SetTrigger(FIELD_MK_1_TRIGGER, ON);
                M2EnterICycle();
            }
            break;

        case MF_OPCODE:
            if (((M2MBRDigit(even) & FLAG_MASK) != 0) != TestTrigger(FIELD_MK_1_TRIGGER)) {
                digit = (M2MBRDigit(even) & DIGIT_MASK) | (TestTrigger(FIELD_MK_1_TRIGGER) ? FLAG_MASK : 0);
                if (!M2Store(digit)) return;
            }
            M2DecrReg(&mars[OR2_MAR], 1);
            M2EnterICycle();
            break;

        case TNS_OPCODE:
            // An even OR2 address reverses the zone and numeric digits
            digit = mbr.digitEven.value;
            M2SetDROdd(M2MBRDigit(FALSE));
            if (TestTrigger(FIRST_CYCLE_DLYD_TRIGGER)) {
                if ((digit == 5) || (digit == 1) || ((digit == 2) && (dr.digit01.value == 0))) {
                    SetTrigger(FL_1_TRIGGER, ON);       // negative sign
                }
            }
            M2DecrReg(&mars[OR2_MAR], 2);
            cycle = E1_CYCLE_MODEL_2;
            break;

        case TNF_OPCODE:
            // An even OR2 address reverses the zone and numeric digits
            if (!M2StorePair(TestTrigger(FIELD_MK_2_TRIGGER) ? 5 : 7, dr.digit01.value)) return;
            M2DecrReg(&mars[OR2_MAR], 2);
            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                M2EnterICycle();
            } else {
                cycle = E1_CYCLE_MODEL_2;
            }
            break;

        case ORF_OPCODE:
        case ANDF_OPCODE:
        case CPFL_OPCODE:
        case EORF_OPCODE:
            digit = M2MBRDigit(even);
            if (opCode == ORF_OPCODE) {
                digit = (digit | M2ShiftDREvenOdd()) & 0x07;
                if (!M2StoreNoFlag(digit)) return;
            } else if (opCode == ANDF_OPCODE) {
                digit = (digit & M2ShiftDREvenOdd()) & 0x07;
                if (!M2StoreNoFlag(digit)) return;
            } else if (opCode == CPFL_OPCODE) {
                digit = (~M2ShiftDREvenOdd()) & 0x07;
                if (TestTrigger(FIELD_MK_1_TRIGGER)) digit |= FLAG_MASK;
                if (!M2Store(digit)) return;
            } else {
                digit = (digit ^ M2ShiftDREvenOdd()) & 0x07;
                if (!M2StoreNoFlag(digit)) return;
            }
            if (digit & DIGIT_MASK) SetTrigger(EZ_TRIGGER, OFF);
            M2DecrReg(&mars[OR2_MAR], 1);
            if (TestTrigger(FIELD_MK_1_TRIGGER)) {
                M2EnterICycle();
            } else {
                cycle = E1_CYCLE_MODEL_2;
            }
            break;

        default:
            M2Panic("E-2 op code not implemented");
            break;
    }
}

// E-3:  multiplicand digit (multiply), quotient digit store (divide)
static void M2StepECycle3(void) {
    int digit = 0;

    switch (opCode) {
        case FMUL_OPCODE:
        case MM_OPCODE:
        case M_OPCODE:
        case OTD_OPCODE:
            M2CopyReg(&mar, &mars[TestTrigger(MULTIPLY_UNITS_TRIGGER) ? OR2_MAR : OR3_MAR]);
            if (!M2Fetch()) return;
            digit = M2MARDigit();
            if (digit & FLAG_MASK) {
                if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                    M2FlipTrigger(HP_TRIGGER);          // multiplicand sign
                }
                if (!TestTrigger(MULTIPLY_UNITS_TRIGGER)) {
                    SetTrigger(FIELD_MK_2_TRIGGER, ON); // last multiplicand digit
                }
            }
            M2ResetDREven();
            M2SetDROdd(digit);
            M2DecrReg(&mar, 1);
            M2CopyReg(&mars[OR3_MAR], &mar);
            if (opCode == OTD_OPCODE) {
                M2CopyReg(&mars[OR2_MAR], &mar);
            }
            cycle = E4_CYCLE_MODEL_2;
            break;

        case FDIV_OPCODE:
        case DM_OPCODE:
        case D_OPCODE:
        case DTO_OPCODE:
            M2CopyReg(&mar, &mars[OR2_MAR]);
            if (!M2Fetch()) return;
            if (TestTrigger(FDIV_TRIGGER)) {
                M2CopyReg(&mars[OR1_MAR], &mar);
            }
            SetTrigger(ADD_MODE_TRIGGER, OFF);
            digit = mqr.digit.value;                    // quotient digit
            if (digit & DIGIT_MASK) {
                SetTrigger(EZ_TRIGGER, OFF);
            }
            if (TestTrigger(DIV_1_CYCLE_TRIGGER)) {
                digit |= FLAG_MASK;                     // quotient field mark
            }
            cycle = E4_CYCLE_MODEL_2;
            if (TestTrigger(DIV_LAST_CYC_TRIGGER)) {
                if (!TestTrigger(HP_TRIGGER)) {
                    digit |= FLAG_MASK;                 // quotient sign
                }
                if (!TestTrigger(FDIV_TRIGGER)) {
                    M2EnterICycle();                    // last quotient digit
                }
            }
            if (!M2Store(digit)) return;
            if (opCode == DTO_OPCODE) {
                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                M2IncrReg(&mars[OR2_MAR], 1);
            }
            break;

        default:
            M2Panic("E-3 op code not implemented");
            break;
    }
}

// E-4:  multiply table look up (multiply), next dividend digit (divide)
static void M2StepECycle4(void) {
    int q2 = 0;
    int digit = 0;
    bool rmgm = FALSE;

    switch (opCode) {
        case FMUL_OPCODE:
        case MM_OPCODE:
        case M_OPCODE:
        case OTD_OPCODE:
            SetTrigger(TWO_DIG_CTRL_TRIGGER, ON);
            q2 = 2 * mqr.digit.value + 10;
            M2SetRegValue(&mar, ((q2 - q2 % 10) + dr.digit01.value) * 10 + q2 % 10);
            if (!M2Fetch()) return;
            M2SetDREven(M2MBRDigit(FALSE));             // product tens digit
            M2SetDROdd(M2MBRDigit(TRUE));               // product units digit
            cycle = E2_CYCLE_MODEL_2;
            break;

        case FDIV_OPCODE:
        case DM_OPCODE:
        case D_OPCODE:
            ClearMQR();
            SetTrigger(ADD_ENT_TRIGGER, ON);
            M2SetComp(ON);
            SetTrigger(DIV_1_CYCLE_TRIGGER, OFF);
            M2CopyReg(&mar, &mars[OR3_MAR]);
            if ((mar.value / 10000 == 0) && (mar.value % 100 == 98)) {
                SetTrigger(DIV_LAST_CYC_TRIGGER, ON);
            }
            if (TestTrigger(DIV_LAST_CYC_TRIGGER)) {
                if (TestTrigger(FDIV_TRIGGER) && (mar.value / 10000 == 0) && (mar.value % 100 == 99)) {
                    M2EnterFPExponentModify();
                    if (TestTrigger(EZ_TRIGGER)) {
                        SetTrigger(EXP_MODIFY_REQD_TRIGGER, OFF);
                    }
                }
            }
            M2IncrReg(&mars[OR3_MAR], 1);
            cycle = E1_CYCLE_MODEL_2;
            break;

        case DTO_OPCODE:
            ClearMQR();
            M2CopyReg(&mar, &mars[OR1_MAR]);
            if (!M2Fetch()) return;
            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {     // skip over this field's field mark
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                M2IncrReg(&mar, 2);
            } else {                                    // find the next field mark, record mark or group mark
                digit = M2MARDigit();
                rmgm = ((digit & RECORD_MARK) == RECORD_MARK);
                if (rmgm) {
                    SetTrigger(REC_MARK_TRIGGER, ON);
                    SetTrigger(DIV_LAST_CYC_TRIGGER, ON);
                }
                if (!((digit & FLAG_MASK) || rmgm)) {
                    M2IncrReg(&mar, 1);
                } else {                                // next divisor field found
                    SetTrigger(ADD_ENT_TRIGGER, ON);
                    M2SetComp(ON);
                    SetTrigger(DIV_1_CYCLE_TRIGGER, OFF);
                    M2DecrReg(&mar, 1);
                    cycle = E1_CYCLE_MODEL_2;
                }
            }
            M2CopyReg(&mars[OR1_MAR], &mar);
            break;

        default:
            M2Panic("E-4 op code not implemented");
            break;
    }
}

// E-5:  clear the product area 00080-00099 two digits per cycle
static void M2StepECycle5(void) {
    switch (opCode) {
        case FMUL_OPCODE:
        case FDIV_OPCODE:
        case MM_OPCODE:
        case LDM_OPCODE:
        case M_OPCODE:
        case LD_OPCODE:
        case OTD_OPCODE:
            if (TestTrigger(FIRST_CYCLE_TRIGGER)) {
                SetTrigger(FIRST_CYCLE_TRIGGER, OFF);
                SetTrigger(FMUL_ENTRY_TRIGGER, OFF);
                SetTrigger(LD_ENTRY_TRIGGER, OFF);
                M2ClearReg(&mars[PR1_MAR]);
                M2SetRegValue(&mar, 81);
            } else {
                M2CopyReg(&mar, &mars[PR1_MAR]);
            }
            if (!M2StorePair(0, 0)) return;
            if (mar.value == 99) {
                SetTrigger(FIRST_CYCLE_TRIGGER, ON);
                cycle = E1_CYCLE_MODEL_2;
            } else {
                M2IncrReg(&mar, 2);
                M2CopyReg(&mars[PR1_MAR], &mar);
            }
            break;

        default:
            M2Panic("E-5 op code not implemented");
            break;
    }

    SetTrigger(E_CYCLE_ENTRY_TRIGGER, OFF);
}
