/********************************************************************
 * COPYRIGHT --
 ********************************************************************
 * Program: -
 * Author:
 * Created: 
 ********************************************************************
 * Tests for ... 
 ********************************************************************/

#include <bur/plctypes.h>

#ifdef _DEFAULT_INCLUDES
#include <AsDefault.h>
#endif

#include "UnitTest.h"
#include <string.h>

/* Task cycles counted by the restore overlap tests (utTrakCtrl runs in Cyclic#1, 800 us) */
#define RESTORE_OVERLAP_CYCLES	5000	/* about 4 s with the assembly powered while the reset is requested */
#define RESTORE_SETTLE_CYCLES	1250	/* about 1 s for the last reset or restore to report its result */

/* Error handling tests: errors are generated on purpose with the mapp CommandError function blocks */
#define ERR_TEST_SEGMENT		2		/* Not the first segment, so a search that just returns the first one fails */
#define ERR_TEST_SHUTTLE		1
#define ERR_TEST_SHUTTLE_ID		"ErrTestSh"
#define ERR_SETTLE_CYCLES		1250	/* about 1 s */
#define ERR_WAIT_CYCLES			12500	/* about 10 s: upper limit of every wait in the error tests, so a missing reaction fails instead of hanging */

static unsigned long cycleCounter;
static unsigned long settleCounter;
static char expectedInitiator[33];
static struct MC_BR_SegCommandError_AcpTrak segCommandError;
static struct MC_BR_AsmCommandError_AcpTrak asmCommandError;
static struct MC_BR_CommandError shCommandError;


_TEST waitForReadyForPowerOn (void)
{
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.ReadyForPowerOn);
	TEST_ASSERT(gTrakCtrl.Status.ReadyForPowerOn);
	
	TEST_DONE;
}

_TEST waitForCommunicationReady (void)
{
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.CommunicationReady);
	TEST_ASSERT(gTrakCtrl.Status.CommunicationReady);	
	
	TEST_DONE;
}

_TEST waitForPLCopenStateDisabled (void)
{
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.PLCopenState.Disabled);
	TEST_ASSERT(gTrakCtrl.Status.PLCopenState.Disabled);
	
	TEST_DONE;
}

_TEST setPowerOnAndCheckStatus (void)
{
	gTrakCtrl.Command.Power = 1;	
	
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.PowerOn);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}

_TEST waitForPLCopenStateReady (void)
{
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.PLCopenState.Ready);	
	TEST_ASSERT(gTrakCtrl.Status.PLCopenState.Ready);
	
	TEST_DONE;
}

_TEST setCommandMoveAbsolute (void)
{
	gTrakCtrl.Command.Move.Absolute = 1;
	gTrakCtrl.Parameter.Move.Position = 0.0;
	gTrakCtrl.Parameter.Move.Speed = 2.0;
	gTrakCtrl.Parameter.Move.Acceleration = 20.0;
	gTrakCtrl.Parameter.Move.Deceleration = 20.0;
	
	TEST_DONE;
}

_TEST waitForMovementAfterCommandMoveAbsolute (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Move.Absolute);
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.MovementDetected);
	TEST_ASSERT(gTrakCtrl.Status.MovementDetected);
	
	TEST_DONE;
}

_TEST waitForMovementAbsoluteStops (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Status.MovementDetected);
	TEST_ASSERT(0 == gTrakCtrl.Status.MovementDetected);
	TEST_DONE;
}

_TEST setCommandMoveVelocity (void)
{
	gTrakCtrl.Command.Move.Velocity = 1;
	gTrakCtrl.Parameter.Move.Position = 0.0;
	gTrakCtrl.Parameter.Move.Speed = 2.0;
	gTrakCtrl.Parameter.Move.Acceleration = 20.0;
	gTrakCtrl.Parameter.Move.Deceleration = 20.0;
	
	TEST_DONE;
}

_TEST waitForMovementAfterCommandMoveVelocity (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Move.Velocity);
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.MovementDetected);
	
	TEST_ASSERT(gTrakCtrl.Status.MovementDetected);

	TEST_DONE;
}

_TEST checkActualSpeedAfterCommandMoveVelocity (void)
{
	TEST_BUSY_CONDITION(2.0 > gTrakCtrl.Status.Shuttle[1].ActVelocity);
	
	TEST_ASSERT(gTrakCtrl.Status.Shuttle[1].Valid);
	TEST_ASSERT_REAL_WITHIN(0.1, 2.0, gTrakCtrl.Status.Shuttle[1].ActVelocity);
	TEST_ASSERT_EQUAL_STRING("Sector_1", gTrakCtrl.Status.Shuttle[1].ActSector);
	
	TEST_DONE;
}

_TEST setCommandHalt (void)
{
	gTrakCtrl.Command.Move.Halt = 1;
	
	TEST_DONE;
}

_TEST waitForMovementStopsAfterCommandHalt (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Move.Halt);
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Status.MovementDetected);
	
	TEST_ASSERT(0 == gTrakCtrl.Status.MovementDetected);
	TEST_ASSERT(gTrakCtrl.Status.Shuttle[1].Valid);
	TEST_ASSERT_EQUAL_REAL(0.0, gTrakCtrl.Status.Shuttle[1].ActVelocity);
	TEST_ASSERT_EQUAL_STRING("Sector_1", gTrakCtrl.Status.Shuttle[1].ActSector);

	TEST_DONE;
}

/* A rejected move must not stop the line: ErrorInfo is filled, Error stays FALSE and the assembly stays powered */
_TEST setRejectedCommandMoveVelocity (void)
{
	gTrakCtrl.Parameter.Move.Acceleration = 0.0;
	gTrakCtrl.Command.Move.Velocity = 1;

	TEST_DONE;
}

_TEST waitForRejectedMoveReported (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Move.Velocity);
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.ErrorInfo.ID);

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT_EQUAL_STRING("MC_BR_ElasticMoveVel", gTrakCtrl.Status.ErrorInfo.Initiator);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);
	TEST_ASSERT(gTrakCtrl.Command.Power);

	gTrakCtrl.Parameter.Move.Acceleration = 20.0;

	TEST_DONE;
}

/* Outside the error state ErrorReset only clears ErrorInfo, nothing is powered off */
_TEST setErrorResetAfterRejectedMove (void)
{
	gTrakCtrl.Command.ErrorReset = 1;

	TEST_DONE;
}

_TEST waitForErrorInfoClearedAfterRejectedMove (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.ErrorReset);

	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT_EQUAL_STRING("", gTrakCtrl.Status.ErrorInfo.Initiator);
	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}

/* A manual identification with an invalid index is rejected with application error 105, without stopping the line */
_TEST setRestoreSetUserIDInvalidIndex (void)
{
	gTrakCtrl.Parameter.Restore.Index = 999;
	strcpy(gTrakCtrl.Parameter.Restore.UserID, "Test");
	gTrakCtrl.Command.Restore.SetUserID = 1;

	TEST_DONE;
}

_TEST waitForRestoreIndexRejected (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Restore.SetUserID);

	TEST_ASSERT_EQUAL_INT(TRAK_APP_ERR_RESTORE_INDEX, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT_EQUAL_STRING("Application", gTrakCtrl.Status.ErrorInfo.Initiator);
	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}

_TEST setErrorResetAfterRestoreIndex (void)
{
	gTrakCtrl.Command.ErrorReset = 1;

	TEST_DONE;
}

_TEST waitForErrorInfoClearedAfterRestoreIndex (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.ErrorReset);

	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT(0 == gTrakCtrl.Status.Error);

	TEST_DONE;
}

/* Movement not commanded by TrakCtrl: the velocity move is frozen with override 0 (TrakCtrl returns to standstill)
   and resumed with override 100. Halt must stop it */
_TEST setOverrideAndCommandMoveVelocity (void)
{
	gTrakCtrl.Parameter.Override.Enable = 1;
	gTrakCtrl.Parameter.Override.Factor = 100.0;
	gTrakCtrl.Command.Move.Velocity = 1;

	TEST_DONE;
}

_TEST waitForMovementWithOverride (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Move.Velocity);
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.MovementDetected);

	TEST_ASSERT(gTrakCtrl.Status.MovementDetected);

	TEST_DONE;
}

_TEST setOverrideFactorZero (void)
{
	gTrakCtrl.Parameter.Override.Factor = 0.0;

	TEST_DONE;
}

_TEST waitForMovementStopsWithOverrideZero (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Status.MovementDetected);

	TEST_ASSERT(0 == gTrakCtrl.Status.MovementDetected);

	TEST_DONE;
}

_TEST setOverrideFactorFull (void)
{
	gTrakCtrl.Parameter.Override.Factor = 100.0;

	TEST_DONE;
}

_TEST waitForUncommandedMovement (void)
{
	TEST_BUSY_CONDITION(0 == gTrakCtrl.Status.MovementDetected);

	TEST_ASSERT(gTrakCtrl.Status.MovementDetected);

	TEST_DONE;
}

_TEST setCommandHaltOnUncommandedMovement (void)
{
	gTrakCtrl.Command.Move.Halt = 1;

	TEST_DONE;
}

_TEST waitForUncommandedMovementHalted (void)
{
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Command.Move.Halt);
	TEST_BUSY_CONDITION(1 == gTrakCtrl.Status.MovementDetected);

	TEST_ASSERT(0 == gTrakCtrl.Status.MovementDetected);
	TEST_ASSERT_EQUAL_REAL(0.0, gTrakCtrl.Status.Shuttle[1].ActVelocity);
	TEST_ASSERT(0 == gTrakCtrl.Status.Error);

	gTrakCtrl.Parameter.Override.Enable = 0;

	TEST_DONE;
}

/* ResetAllShuttleData requested on every cycle during the whole power-on sequence, so it overlaps the automatic
   restore. Both use MC_BR_AsmRestoreShData_AcpTrak_0: the sequences must wait for each other without any rejection */
_TEST setPowerOffBeforeRestoreOverlap (void)
{
	gTrakCtrl.Command.Power = 0;
	cycleCounter = 0;

	TEST_DONE;
}

_TEST waitForPowerOffBeforeRestoreOverlap (void)
{
	TEST_BUSY_CONDITION(gTrakCtrl.Status.PowerOn || (0 == gTrakCtrl.Status.PLCopenState.Disabled));

	TEST_ASSERT(0 == gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}

_TEST powerOnWhileResettingShuttleData (void)
{
	gTrakCtrl.Parameter.Restore.Enable = 1;
	gTrakCtrl.Command.Power = 1;
	gTrakCtrl.Command.Restore.ResetAllShuttleData = 1;

	if (gTrakCtrl.Status.PowerOn)
	{
		cycleCounter++;
	}

	/* Stop early on an error so the next test reports it */
	TEST_BUSY_CONDITION((0 == gTrakCtrl.Status.Error) && (cycleCounter < RESTORE_OVERLAP_CYCLES));

	cycleCounter = 0;

	TEST_DONE;
}

_TEST waitForRestoreOverlapSettled (void)
{
	TEST_BUSY_CONDITION((0 == gTrakCtrl.Status.Error) && (cycleCounter++ < RESTORE_SETTLE_CYCLES));

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT(0 == gTrakCtrl.Command.Restore.ResetAllShuttleData);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);
	TEST_ASSERT(gTrakCtrl.Status.Shuttle[1].Valid);

	gTrakCtrl.Parameter.Restore.Enable = 0;

	TEST_DONE;
}

/* Segment error (mcERROR_STOP_CMD; only it, mcERROR_ENCODER_CMD and mcERROR_CHANNEL_CMD are supported): the initiator
   must be that segment, read from the error info once it is valid */
_TEST triggerSegmentError (void)
{
	strcpy(expectedInitiator, gTrakCtrl.Status.Segment[ERR_TEST_SEGMENT].Name);

	segCommandError.Segment = &gTrakCtrl.Status.Segment[ERR_TEST_SEGMENT].Segment;
	segCommandError.Command = mcERROR_STOP_CMD;
	segCommandError.Execute = 1;
	MC_BR_SegCommandError_AcpTrak(&segCommandError);

	TEST_BUSY_CONDITION((0 == segCommandError.Done) && (0 == segCommandError.Error));

	TEST_ASSERT_EQUAL_INT(0, segCommandError.ErrorID);
	TEST_ASSERT(segCommandError.Done);
	cycleCounter = 0;
	TEST_ASSERT(0 != strlen(expectedInitiator));
	segCommandError.Execute = 0;
	MC_BR_SegCommandError_AcpTrak(&segCommandError);

	TEST_DONE;
}

_TEST waitForSegmentErrorInitiator (void)
{
	/* ErrorInfo.Text is written at the end of the initiator search, whether an initiator was found or not */
	TEST_BUSY_CONDITION(((0 == gTrakCtrl.Status.Error) || (0 == strlen(gTrakCtrl.Status.ErrorInfo.Text)))
		&& (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT(gTrakCtrl.Status.Error);

	TEST_INFO(gTrakCtrl.Status.ErrorInfo.Text);
	TEST_ASSERT_EQUAL_STRING(expectedInitiator, gTrakCtrl.Status.ErrorInfo.Initiator);
	TEST_ASSERT(0 != gTrakCtrl.Status.ErrorInfo.ID);

	TEST_DONE;
}

_TEST setErrorResetAfterSegmentError (void)
{
	gTrakCtrl.Command.ErrorReset = 1;
	cycleCounter = 0;

	TEST_DONE;
}

/* The reset powers the assembly off */
_TEST waitForResetAfterSegmentError (void)
{
	TEST_BUSY_CONDITION((gTrakCtrl.Status.Error || (0 == gTrakCtrl.Status.PLCopenState.Disabled))
		&& (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT(0 == gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}

_TEST setPowerOnAfterSegmentError (void)
{
	gTrakCtrl.Command.Power = 1;
	cycleCounter = 0;
	settleCounter = 0;

	TEST_DONE;
}

_TEST waitForPowerOnAfterSegmentError (void)
{
	TEST_BUSY_CONDITION(((0 == gTrakCtrl.Status.PowerOn) || (0 == gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Valid))
		&& (0 == gTrakCtrl.Status.Error) && (cycleCounter++ < ERR_WAIT_CYCLES));
	TEST_BUSY_CONDITION((0 == gTrakCtrl.Status.Error) && (settleCounter++ < ERR_SETTLE_CYCLES));

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);
	TEST_ASSERT(gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Valid);

	TEST_DONE;
}

/* Shuttle error: the shuttle gets a known UserID first, so the expected initiator is not an empty name */
_TEST setShuttleUserIDForErrorTest (void)
{
	gTrakCtrl.Parameter.Restore.Index = ERR_TEST_SHUTTLE;
	strcpy(gTrakCtrl.Parameter.Restore.UserID, ERR_TEST_SHUTTLE_ID);
	gTrakCtrl.Command.Restore.SetUserID = 1;
	cycleCounter = 0;

	TEST_DONE;
}

_TEST waitForShuttleUserIDForErrorTest (void)
{
	TEST_BUSY_CONDITION(0 != strcmp(ERR_TEST_SHUTTLE_ID, gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Name)
		&& (0 == gTrakCtrl.Status.ErrorInfo.ID) && (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT_EQUAL_STRING(ERR_TEST_SHUTTLE_ID, gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Name);

	TEST_DONE;
}

_TEST triggerShuttleError (void)
{
	shCommandError.Axis = &gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Axis;
	shCommandError.Command = mcERROR_STOP_CMD;
	shCommandError.Execute = 1;
	MC_BR_CommandError(&shCommandError);

	TEST_BUSY_CONDITION((0 == shCommandError.Done) && (0 == shCommandError.Error));

	TEST_ASSERT_EQUAL_INT(0, shCommandError.ErrorID);
	TEST_ASSERT(shCommandError.Done);
	cycleCounter = 0;
	shCommandError.Execute = 0;
	MC_BR_CommandError(&shCommandError);

	TEST_DONE;
}

_TEST waitForShuttleErrorInitiator (void)
{
	TEST_BUSY_CONDITION(((0 == gTrakCtrl.Status.Error) || (0 == strlen(gTrakCtrl.Status.ErrorInfo.Text)))
		&& (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT(gTrakCtrl.Status.Error);

	TEST_INFO(gTrakCtrl.Status.ErrorInfo.Text);
	TEST_ASSERT_EQUAL_STRING(ERR_TEST_SHUTTLE_ID, gTrakCtrl.Status.ErrorInfo.Initiator);
	TEST_ASSERT(0 != gTrakCtrl.Status.ErrorInfo.ID);

	TEST_DONE;
}

_TEST setErrorResetAfterShuttleError (void)
{
	gTrakCtrl.Command.ErrorReset = 1;
	cycleCounter = 0;

	TEST_DONE;
}

/* A shuttle error is reset with MC_Reset on the shuttle, then the assembly is powered off */
_TEST waitForResetAfterShuttleError (void)
{
	TEST_BUSY_CONDITION((gTrakCtrl.Status.Error || (0 == gTrakCtrl.Status.PLCopenState.Disabled))
		&& (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT(0 == gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}

_TEST setPowerOnAfterShuttleError (void)
{
	gTrakCtrl.Command.Power = 1;
	cycleCounter = 0;
	settleCounter = 0;

	TEST_DONE;
}

_TEST waitForPowerOnAfterShuttleError (void)
{
	TEST_BUSY_CONDITION(((0 == gTrakCtrl.Status.PowerOn) || (0 == gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Valid))
		&& (0 == gTrakCtrl.Status.Error) && (cycleCounter++ < ERR_WAIT_CYCLES));
	TEST_BUSY_CONDITION((0 == gTrakCtrl.Status.Error) && (settleCounter++ < ERR_SETTLE_CYCLES));

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT(gTrakCtrl.Status.PowerOn);
	TEST_ASSERT(gTrakCtrl.Status.Shuttle[ERR_TEST_SHUTTLE].Valid);

	TEST_DONE;
}

/* Assembly error (only mcERROR_STOP_CMD is supported, in AssemblyReady): all segments, their shuttles and the assembly go
   to ErrorStop. mapp logs it on the assembly, so the initiator must be "Assembly" */
_TEST triggerAssemblyError (void)
{
	asmCommandError.Assembly = &gAssembly_1;
	asmCommandError.Command = mcERROR_STOP_CMD;
	asmCommandError.Execute = 1;
	MC_BR_AsmCommandError_AcpTrak(&asmCommandError);

	TEST_BUSY_CONDITION((0 == asmCommandError.Done) && (0 == asmCommandError.Error));

	TEST_ASSERT_EQUAL_INT(0, asmCommandError.ErrorID);
	TEST_ASSERT(asmCommandError.Done);
	cycleCounter = 0;
	asmCommandError.Execute = 0;
	MC_BR_AsmCommandError_AcpTrak(&asmCommandError);

	TEST_DONE;
}

_TEST waitForAssemblyErrorInitiator (void)
{
	TEST_BUSY_CONDITION(((0 == gTrakCtrl.Status.Error) || (0 == strlen(gTrakCtrl.Status.ErrorInfo.Text)))
		&& (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT(gTrakCtrl.Status.Error);

	TEST_INFO(gTrakCtrl.Status.ErrorInfo.Text);
	TEST_ASSERT_EQUAL_STRING("Assembly", gTrakCtrl.Status.ErrorInfo.Initiator);
	TEST_ASSERT(0 != gTrakCtrl.Status.ErrorInfo.ID);

	TEST_DONE;
}

_TEST setErrorResetAfterAssemblyError (void)
{
	gTrakCtrl.Command.ErrorReset = 1;
	cycleCounter = 0;

	TEST_DONE;
}

_TEST waitForResetAfterAssemblyError (void)
{
	TEST_BUSY_CONDITION((gTrakCtrl.Status.Error || (0 == gTrakCtrl.Status.PLCopenState.Disabled))
		&& (cycleCounter++ < ERR_WAIT_CYCLES));

	TEST_ASSERT(0 == gTrakCtrl.Status.Error);
	TEST_ASSERT_EQUAL_INT(0, gTrakCtrl.Status.ErrorInfo.ID);
	TEST_ASSERT(0 == gTrakCtrl.Status.PowerOn);

	TEST_DONE;
}


/*
B+R UnitTest: This is generated code.
Do not edit! Do not move!
Description: UnitTest Testprogramm infrastructure (TestSet).
LastUpdated: 2025-09-17 11:53:31Z
By B+R UnitTest Helper Version: 2.0.0.0
*/
UNITTEST_FIXTURES(fixtures)
{
	new_TestFixture("waitForReadyForPowerOn", waitForReadyForPowerOn), 
	new_TestFixture("waitForCommunicationReady", waitForCommunicationReady), 
	new_TestFixture("waitForPLCopenStateDisabled", waitForPLCopenStateDisabled), 
	new_TestFixture("setPowerOnAndCheckStatus", setPowerOnAndCheckStatus), 
	new_TestFixture("waitForPLCopenStateReady", waitForPLCopenStateReady), 
	new_TestFixture("setCommandMoveAbsolute", setCommandMoveAbsolute), 
	new_TestFixture("waitForMovementAfterCommandMoveAbsolute", waitForMovementAfterCommandMoveAbsolute), 
	new_TestFixture("waitForMovementAbsoluteStops", waitForMovementAbsoluteStops), 
	new_TestFixture("setCommandMoveVelocity", setCommandMoveVelocity), 
	new_TestFixture("waitForMovementAfterCommandMoveVelocity", waitForMovementAfterCommandMoveVelocity), 
	new_TestFixture("checkActualSpeedAfterCommandMoveVelocity", checkActualSpeedAfterCommandMoveVelocity), 
	new_TestFixture("setCommandHalt", setCommandHalt), 
	new_TestFixture("waitForMovementStopsAfterCommandHalt", waitForMovementStopsAfterCommandHalt),
	new_TestFixture("setRejectedCommandMoveVelocity", setRejectedCommandMoveVelocity),
	new_TestFixture("waitForRejectedMoveReported", waitForRejectedMoveReported),
	new_TestFixture("setErrorResetAfterRejectedMove", setErrorResetAfterRejectedMove),
	new_TestFixture("waitForErrorInfoClearedAfterRejectedMove", waitForErrorInfoClearedAfterRejectedMove),
	new_TestFixture("setRestoreSetUserIDInvalidIndex", setRestoreSetUserIDInvalidIndex),
	new_TestFixture("waitForRestoreIndexRejected", waitForRestoreIndexRejected),
	new_TestFixture("setErrorResetAfterRestoreIndex", setErrorResetAfterRestoreIndex),
	new_TestFixture("waitForErrorInfoClearedAfterRestoreIndex", waitForErrorInfoClearedAfterRestoreIndex),
	new_TestFixture("setOverrideAndCommandMoveVelocity", setOverrideAndCommandMoveVelocity),
	new_TestFixture("waitForMovementWithOverride", waitForMovementWithOverride),
	new_TestFixture("setOverrideFactorZero", setOverrideFactorZero),
	new_TestFixture("waitForMovementStopsWithOverrideZero", waitForMovementStopsWithOverrideZero),
	new_TestFixture("setOverrideFactorFull", setOverrideFactorFull),
	new_TestFixture("waitForUncommandedMovement", waitForUncommandedMovement),
	new_TestFixture("setCommandHaltOnUncommandedMovement", setCommandHaltOnUncommandedMovement),
	new_TestFixture("waitForUncommandedMovementHalted", waitForUncommandedMovementHalted),
	new_TestFixture("setPowerOffBeforeRestoreOverlap", setPowerOffBeforeRestoreOverlap),
	new_TestFixture("waitForPowerOffBeforeRestoreOverlap", waitForPowerOffBeforeRestoreOverlap),
	new_TestFixture("powerOnWhileResettingShuttleData", powerOnWhileResettingShuttleData),
	new_TestFixture("waitForRestoreOverlapSettled", waitForRestoreOverlapSettled),
	new_TestFixture("triggerSegmentError", triggerSegmentError),
	new_TestFixture("waitForSegmentErrorInitiator", waitForSegmentErrorInitiator),
	new_TestFixture("setErrorResetAfterSegmentError", setErrorResetAfterSegmentError),
	new_TestFixture("waitForResetAfterSegmentError", waitForResetAfterSegmentError),
	new_TestFixture("setPowerOnAfterSegmentError", setPowerOnAfterSegmentError),
	new_TestFixture("waitForPowerOnAfterSegmentError", waitForPowerOnAfterSegmentError),
	new_TestFixture("setShuttleUserIDForErrorTest", setShuttleUserIDForErrorTest),
	new_TestFixture("waitForShuttleUserIDForErrorTest", waitForShuttleUserIDForErrorTest),
	new_TestFixture("triggerShuttleError", triggerShuttleError),
	new_TestFixture("waitForShuttleErrorInitiator", waitForShuttleErrorInitiator),
	new_TestFixture("setErrorResetAfterShuttleError", setErrorResetAfterShuttleError),
	new_TestFixture("waitForResetAfterShuttleError", waitForResetAfterShuttleError),
	new_TestFixture("setPowerOnAfterShuttleError", setPowerOnAfterShuttleError),
	new_TestFixture("waitForPowerOnAfterShuttleError", waitForPowerOnAfterShuttleError),
	new_TestFixture("triggerAssemblyError", triggerAssemblyError),
	new_TestFixture("waitForAssemblyErrorInitiator", waitForAssemblyErrorInitiator),
	new_TestFixture("setErrorResetAfterAssemblyError", setErrorResetAfterAssemblyError),
	new_TestFixture("waitForResetAfterAssemblyError", waitForResetAfterAssemblyError),
};

UNITTEST_CALLER_COMPLETE_EXPLICIT(Set_Testcases, "Set_Testcases", 0, 0, fixtures, 0, 0, 0);

