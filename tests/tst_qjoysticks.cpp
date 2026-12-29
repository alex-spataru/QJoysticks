/*
 * Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include <QJoysticks.h>

#include <QJoysticks/ScriptedJoysticks.h>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#ifdef QJOYSTICKS_TEST_VIRTUAL_JOYSTICK
#  include <QKeyEvent>
#endif

/**
 * @brief Drives QJoysticks through the scripted backend, so every test runs with no joystick
 *        attached and no SDL event loop.
 */
class tst_QJoysticks : public QObject {
  Q_OBJECT

private slots:
  void emptySystem();
  void attachRegistersDevice();
  void gamepadReportsInTheGamepadLayout();
  void rawDeviceKeepsEveryInput();
  void gamepadNamesAreTheBackendsNames();
  void eventsUpdateState();
  void outOfRangeInputIsIgnored();
  void detachReassignsIds();
  void blacklistNeutralizesAndSilences();
  void blacklistSortsLast();
  void blacklistSurvivesReattach();
  void blacklistSurvivesLeavingSettings();
  void lookupByGuidAndInstance();
  void rumbleReachesBackend();
  void staleEventIsDropped();
  void pollIntervalIsForwarded();
  void hatAngles_data();
  void hatAngles();
  void axisValueClamps();
  void sdlBackendStarts();
  void keyboardJoystickReportsKeys();
};

//--------------------------------------------------------------------------------------------------
// Device list
//--------------------------------------------------------------------------------------------------

/**
 * @brief A system with nothing attached answers every query without a device.
 */
void tst_QJoysticks::emptySystem()
{
  QJoysticks joysticks(new ScriptedJoysticks);

  QVERIFY(joysticks.available());
  QCOMPARE(joysticks.count(), 0);
  QCOMPARE(joysticks.nonBlacklistedCount(), 0);
  QVERIFY(joysticks.deviceNames().isEmpty());
  QVERIFY(!joysticks.joystickExists(0));
  QVERIFY(!joysticks.blacklistPersistent());
  QVERIFY(joysticks.sdlJoysticks() == nullptr);
}

/**
 * @brief Attaching a device registers it with its shape and identity and announces it.
 */
void tst_QJoysticks::attachRegistersDevice()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);

  QSignalSpy countSpy(&joysticks, &QJoysticks::countChanged);
  QSignalSpy addedSpy(&joysticks, &QJoysticks::joystickAdded);

  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("abc123"), 6, 12, 1);

  QCOMPARE(joysticks.count(), 1);
  QCOMPARE(countSpy.count(), 1);
  QCOMPARE(addedSpy.count(), 1);
  QCOMPARE(addedSpy.at(0).at(0).toString(), QStringLiteral("abc123"));
  QCOMPARE(addedSpy.at(0).at(1).toString(), QStringLiteral("Pad"));
  QCOMPARE(addedSpy.at(0).at(2).toInt(), instance);

  QCOMPARE(joysticks.getName(0), QStringLiteral("Pad"));
  QCOMPARE(joysticks.getGuid(0), QStringLiteral("abc123"));
  QCOMPARE(joysticks.getInstanceId(0), instance);
  QCOMPARE(joysticks.getNumAxes(0), 6);
  QCOMPARE(joysticks.getNumButtons(0), 12);
  QCOMPARE(joysticks.getNumPOVs(0), 1);
  QCOMPARE(joysticks.getPOV(0, 0), -1);
  QCOMPARE(joysticks.deviceNames(), QStringList{QStringLiteral("Pad")});
  QVERIFY(!joysticks.isBlacklisted(0));
}

/**
 * @brief A gamepad has the gamepad shape whatever the pad: six axes, the full button list with
 *        the D-pad in it, and no POV, so a POV event for it is dropped.
 */
void tst_QJoysticks::gamepadReportsInTheGamepadLayout()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);

  const int instance =
    backend->attachGamepad(QStringLiteral("Pad"), QStringLiteral("g"), QStringLiteral("xboxone"));

  QVERIFY(joysticks.isGamepad(0));
  QCOMPARE(joysticks.getType(0), QStringLiteral("xboxone"));
  QCOMPARE(joysticks.getNumAxes(0), kQJoysticksGamepadAxes);
  QCOMPARE(joysticks.getNumButtons(0), kQJoysticksGamepadButtons);
  QCOMPARE(joysticks.getNumPOVs(0), 0);
  QVERIFY(joysticks.hasButton(0, 11));
  QVERIFY(!joysticks.hasButton(0, kQJoysticksGamepadButtons));
  QCOMPARE(joysticks.getButtonLabel(0, 0), QStringLiteral("A"));
  QVERIFY(joysticks.getButtonLabel(0, 11).isEmpty());

  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);
  QSignalSpy povSpy(&joysticks, &QJoysticks::povChanged);

  QVERIFY(backend->setButton(instance, 11, true));
  QVERIFY(backend->setPOV(instance, 0, 0));

  QCOMPARE(buttonSpy.count(), 1);
  QCOMPARE(buttonSpy.at(0).at(1).toInt(), 11);
  QVERIFY(joysticks.getButton(0, 11));
  QCOMPARE(povSpy.count(), 0);
}

/**
 * @brief A device that is not a gamepad keeps every axis its driver reports, over the whole
 *        range, and has no gamepad facts: nothing is reordered, dropped or rescaled.
 */
void tst_QJoysticks::rawDeviceKeepsEveryInput()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);

  const int instance = backend->attach(QStringLiteral("Throttle"), QStringLiteral("g"), 8, 4, 1);

  QVERIFY(!joysticks.isGamepad(0));
  QVERIFY(joysticks.getType(0).isEmpty());
  QCOMPARE(joysticks.getNumAxes(0), 8);
  QCOMPARE(joysticks.getNumPOVs(0), 1);
  QVERIFY(joysticks.hasButton(0, 3));
  QVERIFY(!joysticks.hasButton(0, 4));
  QVERIFY(joysticks.getButtonLabel(0, 0).isEmpty());

  QVERIFY(backend->setAxis(instance, 6, 1.0));
  QVERIFY(backend->setAxis(instance, 7, -1.0));
  QVERIFY(backend->setPOV(instance, 0, 90));

  QCOMPARE(joysticks.getAxis(0, 6), 1.0);
  QCOMPARE(joysticks.getAxis(0, 7), -1.0);
  QCOMPARE(joysticks.getPOV(0, 0), 90);
}

/**
 * @brief The names of the gamepad layout are the ones SDL's mapping strings use, in SDL's
 *        order. A host that writes them to a file keeps the same list; this is where a change
 *        in SDL would show.
 */
void tst_QJoysticks::gamepadNamesAreTheBackendsNames()
{
#ifdef QJOYSTICKS_TEST_SDL
  const QStringList axes{QStringLiteral("leftx"),
                         QStringLiteral("lefty"),
                         QStringLiteral("rightx"),
                         QStringLiteral("righty"),
                         QStringLiteral("lefttrigger"),
                         QStringLiteral("righttrigger")};
  const QStringList buttons{QStringLiteral("a"),
                            QStringLiteral("b"),
                            QStringLiteral("x"),
                            QStringLiteral("y"),
                            QStringLiteral("back"),
                            QStringLiteral("guide"),
                            QStringLiteral("start"),
                            QStringLiteral("leftstick"),
                            QStringLiteral("rightstick"),
                            QStringLiteral("leftshoulder"),
                            QStringLiteral("rightshoulder"),
                            QStringLiteral("dpup"),
                            QStringLiteral("dpdown"),
                            QStringLiteral("dpleft"),
                            QStringLiteral("dpright"),
                            QStringLiteral("misc1"),
                            QStringLiteral("paddle1"),
                            QStringLiteral("paddle2"),
                            QStringLiteral("paddle3"),
                            QStringLiteral("paddle4"),
                            QStringLiteral("touchpad"),
                            QStringLiteral("misc2"),
                            QStringLiteral("misc3"),
                            QStringLiteral("misc4"),
                            QStringLiteral("misc5"),
                            QStringLiteral("misc6")};

  QCOMPARE(axes.count(), kQJoysticksGamepadAxes);
  QCOMPARE(buttons.count(), kQJoysticksGamepadButtons);
  for (int i = 0; i < axes.count(); ++i)
    QCOMPARE(QJoysticks::gamepadAxisName(i), axes.at(i));

  for (int i = 0; i < buttons.count(); ++i)
    QCOMPARE(QJoysticks::gamepadButtonName(i), buttons.at(i));

  QVERIFY(QJoysticks::gamepadAxisName(-1).isEmpty());
  QVERIFY(QJoysticks::gamepadButtonName(kQJoysticksGamepadButtons).isEmpty());
#else
  QSKIP("Built without SDL");
#endif
}

/**
 * @brief Detaching the first of two devices moves the second to ID 0, and its events follow.
 */
void tst_QJoysticks::detachReassignsIds()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);

  const int first  = backend->attach(QStringLiteral("First"), QStringLiteral("g1"), 2, 2, 0);
  const int second = backend->attach(QStringLiteral("Second"), QStringLiteral("g2"), 2, 2, 0);
  QCOMPARE(joysticks.indexOfInstance(second), 1);

  QSignalSpy removedSpy(&joysticks, &QJoysticks::joystickRemoved);
  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);

  QVERIFY(backend->detach(first));
  QVERIFY(!backend->detach(first));

  QCOMPARE(joysticks.count(), 1);
  QCOMPARE(removedSpy.count(), 1);
  QCOMPARE(removedSpy.at(0).at(0).toString(), QStringLiteral("g1"));
  QCOMPARE(removedSpy.at(0).at(2).toInt(), first);
  QCOMPARE(joysticks.getName(0), QStringLiteral("Second"));
  QCOMPARE(joysticks.indexOfInstance(second), 0);
  QCOMPARE(joysticks.indexOfInstance(first), -1);

  QVERIFY(backend->setAxis(second, 1, 0.5));
  QVERIFY(!backend->setAxis(first, 1, 0.5));
  QCOMPARE(axisSpy.count(), 1);
  QCOMPARE(axisSpy.at(0).at(0).toInt(), 0);
}

/**
 * @brief A device is found by GUID and by instance ID; unknown keys answer -1.
 */
void tst_QJoysticks::lookupByGuidAndInstance()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);

  const int a = backend->attach(QStringLiteral("A"), QStringLiteral("same"), 1, 1, 0);
  const int b = backend->attach(QStringLiteral("B"), QStringLiteral("same"), 1, 1, 0);
  const int c = backend->attach(QStringLiteral("C"), QString(), 1, 1, 0);

  QCOMPARE(joysticks.indexOfGuid(QStringLiteral("same")), 0);
  QCOMPARE(joysticks.indexOfGuid(QStringLiteral("other")), -1);
  QCOMPARE(joysticks.indexOfGuid(QString()), -1);
  QCOMPARE(joysticks.indexOfInstance(a), 0);
  QCOMPARE(joysticks.indexOfInstance(b), 1);
  QCOMPARE(joysticks.indexOfInstance(c), 2);
  QCOMPARE(joysticks.indexOfInstance(9999), -1);
}

//--------------------------------------------------------------------------------------------------
// Events
//--------------------------------------------------------------------------------------------------

/**
 * @brief Axis, button and POV events are stored and reported by device ID.
 */
void tst_QJoysticks::eventsUpdateState()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 4, 4, 1);

  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);
  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);
  QSignalSpy povSpy(&joysticks, &QJoysticks::povChanged);

  QVERIFY(backend->setAxis(instance, 2, -0.25));
  QVERIFY(backend->setButton(instance, 3, true));
  QVERIFY(backend->setPOV(instance, 0, 90));

  QCOMPARE(joysticks.getAxis(0, 2), -0.25);
  QCOMPARE(joysticks.getButton(0, 3), true);
  QCOMPARE(joysticks.getPOV(0, 0), 90);

  QCOMPARE(axisSpy.count(), 1);
  QCOMPARE(axisSpy.at(0).at(1).toInt(), 2);
  QCOMPARE(axisSpy.at(0).at(2).toDouble(), -0.25);
  QCOMPARE(buttonSpy.count(), 1);
  QCOMPARE(buttonSpy.at(0).at(1).toInt(), 3);
  QCOMPARE(buttonSpy.at(0).at(2).toBool(), true);
  QCOMPARE(povSpy.count(), 1);
  QCOMPARE(povSpy.at(0).at(2).toInt(), 90);

  QVERIFY(backend->setAxis(instance, 0, 7.0));
  QCOMPARE(joysticks.getAxis(0, 0), 1.0);
}

/**
 * @brief Inputs a device does not have, and devices that do not exist, change nothing.
 */
void tst_QJoysticks::outOfRangeInputIsIgnored()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 2, 2, 1);

  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);
  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);
  QSignalSpy povSpy(&joysticks, &QJoysticks::povChanged);

  QVERIFY(backend->setAxis(instance, 2, 1.0));
  QVERIFY(backend->setAxis(instance, -1, 1.0));
  QVERIFY(backend->setButton(instance, 99, true));
  QVERIFY(backend->setPOV(instance, 1, 180));

  QCOMPARE(axisSpy.count(), 0);
  QCOMPARE(buttonSpy.count(), 0);
  QCOMPARE(povSpy.count(), 0);

  QCOMPARE(joysticks.getAxis(0, 5), 0.0);
  QCOMPARE(joysticks.getAxis(3, 0), 0.0);
  QCOMPARE(joysticks.getButton(0, -1), false);
  QCOMPARE(joysticks.getPOV(0, 4), -1);
  QCOMPARE(joysticks.getNumAxes(3), -1);
  QCOMPARE(joysticks.getNumButtons(-1), -1);
  QCOMPARE(joysticks.getNumPOVs(3), -1);
  QCOMPARE(joysticks.getInstanceId(3), -1);
  QCOMPARE(joysticks.getName(3), QStringLiteral("Invalid Joystick"));
  QVERIFY(joysticks.getGuid(3).isEmpty());
  QVERIFY(joysticks.isBlacklisted(3));
  QVERIFY(joysticks.getInputDevice(3) == nullptr);

  joysticks.setBlacklisted(3, true);
  joysticks.rumble(3, 1.0, 100);
  QCOMPARE(joysticks.count(), 1);
}

/**
 * @brief An event that names a device no longer in the list is dropped without touching it.
 */
void tst_QJoysticks::staleEventIsDropped()
{
  QJoysticks joysticks(new ScriptedJoysticks);
  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);

  QJoystickDevice stranger;
  stranger.id   = 0;
  stranger.axes = QList<double>{0.0, 0.0};

  QJoystickAxisEvent event;
  event.joystick = &stranger;
  event.axis     = 0;
  event.value    = 1.0;
  Q_EMIT joysticks.axisEvent(event);

  QJoystickAxisEvent orphan;
  Q_EMIT joysticks.axisEvent(orphan);

  QCOMPARE(axisSpy.count(), 0);
  QCOMPARE(stranger.axes.at(0), 0.0);
}

//--------------------------------------------------------------------------------------------------
// Blacklist
//--------------------------------------------------------------------------------------------------

/**
 * @brief Blacklisting puts the device at rest, in its stored state and in one report, then
 *        its events stop.
 */
void tst_QJoysticks::blacklistNeutralizesAndSilences()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 2, 3, 1);
  QVERIFY(backend->setAxis(instance, 0, 1.0));
  QVERIFY(backend->setButton(instance, 1, true));
  QVERIFY(backend->setPOV(instance, 0, 90));

  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);
  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);
  QSignalSpy povSpy(&joysticks, &QJoysticks::povChanged);

  joysticks.setBlacklisted(0, true);

  QCOMPARE(joysticks.getAxis(0, 0), 0.0);
  QCOMPARE(joysticks.getButton(0, 1), false);
  QCOMPARE(joysticks.getPOV(0, 0), -1);

  QCOMPARE(axisSpy.count(), 2);
  QCOMPARE(axisSpy.at(0).at(2).toDouble(), 0.0);
  QCOMPARE(buttonSpy.count(), 3);
  QCOMPARE(buttonSpy.at(0).at(2).toBool(), false);
  QCOMPARE(povSpy.count(), 1);
  QCOMPARE(povSpy.at(0).at(2).toInt(), -1);
  QVERIFY(joysticks.isBlacklisted(0));
  QCOMPARE(joysticks.nonBlacklistedCount(), 0);

  QVERIFY(backend->setAxis(instance, 0, -1.0));
  QVERIFY(backend->setButton(instance, 0, true));
  QCOMPARE(axisSpy.count(), 2);
  QCOMPARE(buttonSpy.count(), 3);

  joysticks.setBlacklisted(0, false);
  QVERIFY(backend->setAxis(instance, 0, -1.0));
  QCOMPARE(axisSpy.count(), 3);
  QCOMPARE(joysticks.nonBlacklistedCount(), 1);
}

/**
 * @brief With sorting on, a blacklisted device is listed after the enabled ones.
 */
void tst_QJoysticks::blacklistSortsLast()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int first  = backend->attach(QStringLiteral("First"), QStringLiteral("g1"), 1, 1, 0);
  const int second = backend->attach(QStringLiteral("Second"), QStringLiteral("g2"), 1, 1, 0);

  joysticks.setSortJoysticksByBlacklistState(true);
  joysticks.setBlacklisted(0, true);

  QCOMPARE(joysticks.getName(0), QStringLiteral("Second"));
  QCOMPARE(joysticks.getName(1), QStringLiteral("First"));
  QCOMPARE(joysticks.indexOfInstance(first), 1);
  QCOMPARE(joysticks.indexOfInstance(second), 0);
  QVERIFY(joysticks.isBlacklisted(1));

  joysticks.setSortJoysticksByBlacklistState(false);
  QCOMPARE(joysticks.getName(0), QStringLiteral("First"));
  QVERIFY(joysticks.isBlacklisted(0));
}

/**
 * @brief A blacklisted device is still blacklisted when it is unplugged and plugged back in.
 */
void tst_QJoysticks::blacklistSurvivesReattach()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);

  joysticks.setBlacklisted(0, true);
  QVERIFY(backend->detach(instance));
  QCOMPARE(joysticks.count(), 0);

  const int again = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);
  QVERIFY(again != instance);
  QVERIFY(joysticks.isBlacklisted(0));
}

/**
 * @brief An entry that only QSettings knew is kept when the blacklist goes back to memory.
 *        QSettings is pointed at a temporary directory, so the user's settings are not read
 *        or written.
 */
void tst_QJoysticks::blacklistSurvivesLeavingSettings()
{
  QTemporaryDir directory;
  QVERIFY(directory.isValid());

  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
  QCoreApplication::setOrganizationName(QStringLiteral("QJoysticksTests"));
  QCoreApplication::setApplicationName(QStringLiteral("tst_qjoysticks"));

  {
    QSettings stored;
    stored.beginGroup(QStringLiteral("Blacklisted Joysticks"));
    stored.setValue(QStringLiteral("Pad"), true);
  }

  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);
  QVERIFY(!joysticks.isBlacklisted(0));

  joysticks.setBlacklistPersistent(true);
  QVERIFY(joysticks.blacklistPersistent());
  QVERIFY(joysticks.isBlacklisted(0));

  joysticks.setBlacklistPersistent(false);
  QVERIFY(!joysticks.blacklistPersistent());
  QVERIFY(backend->detach(instance));
  (void)backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);
  QVERIFY(joysticks.isBlacklisted(0));
}

//--------------------------------------------------------------------------------------------------
// Backend pass-through
//--------------------------------------------------------------------------------------------------

/**
 * @brief A rumble request reaches the backend for an enabled device only.
 */
void tst_QJoysticks::rumbleReachesBackend()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  (void)backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);

  joysticks.rumble(0, 0.5, 200);
  QCOMPARE(backend->rumbleCount(), 1);

  joysticks.rumble(0, 0.5, 0);
  QCOMPARE(backend->rumbleCount(), 1);

  joysticks.setBlacklisted(0, true);
  joysticks.rumble(0, 0.5, 200);
  QCOMPARE(backend->rumbleCount(), 1);
}

/**
 * @brief The poll interval a host sets is handed to the backend.
 */
void tst_QJoysticks::pollIntervalIsForwarded()
{
  QJoysticks joysticks(new ScriptedJoysticks);

  joysticks.setPollInterval(20);
  QCOMPARE(joysticks.pollInterval(), 20);

  QJoysticks none(nullptr, nullptr);
  none.setPollInterval(20);
  QCOMPARE(none.pollInterval(), 0);
  QVERIFY(!none.available());
}

//--------------------------------------------------------------------------------------------------
// Conversions
//--------------------------------------------------------------------------------------------------

/**
 * @brief Hat masks (up 1, right 2, down 4, left 8) and the angle each one reads as.
 */
void tst_QJoysticks::hatAngles_data()
{
  QTest::addColumn<int>("mask");
  QTest::addColumn<int>("angle");

  QTest::newRow("centered") << 0x00 << -1;
  QTest::newRow("up") << 0x01 << 0;
  QTest::newRow("right-up") << 0x03 << 45;
  QTest::newRow("right") << 0x02 << 90;
  QTest::newRow("right-down") << 0x06 << 135;
  QTest::newRow("down") << 0x04 << 180;
  QTest::newRow("left-down") << 0x0C << 225;
  QTest::newRow("left") << 0x08 << 270;
  QTest::newRow("left-up") << 0x09 << 315;
  QTest::newRow("up-and-down") << 0x05 << -1;
  QTest::newRow("left-and-right") << 0x0A << -1;
  QTest::newRow("high-bits-ignored") << 0xF1 << 0;
}

/**
 * @brief Checks one row of the hat table.
 */
void tst_QJoysticks::hatAngles()
{
  QFETCH(int, mask);
  QFETCH(int, angle);
  QCOMPARE(QJoystickBackend::hatAngle(mask), angle);
}

/**
 * @brief A raw 16-bit axis reading maps onto -1 to 1, with the extra negative step clamped.
 */
void tst_QJoysticks::axisValueClamps()
{
  QCOMPARE(QJoystickBackend::axisValue(0), 0.0);
  QCOMPARE(QJoystickBackend::axisValue(32767), 1.0);
  QCOMPARE(QJoystickBackend::axisValue(-32767), -1.0);
  QCOMPARE(QJoystickBackend::axisValue(-32768), -1.0);
  QVERIFY(qAbs(QJoystickBackend::axisValue(16384) - 0.5) < 0.001);
}

//--------------------------------------------------------------------------------------------------
// SDL
//--------------------------------------------------------------------------------------------------

/**
 * @brief The SDL backend starts and stops with nothing attached. Skipped in a build without
 *        SDL and on a machine whose input stack SDL cannot start.
 */
void tst_QJoysticks::sdlBackendStarts()
{
#ifdef QJOYSTICKS_TEST_SDL
  QJoysticks joysticks;
  if (!joysticks.available())
    QSKIP("SDL could not start the gamepad subsystem on this machine");

  QVERIFY(joysticks.sdlJoysticks() != nullptr);
  QCOMPARE(joysticks.pollInterval(), 10);

  joysticks.setPollInterval(0);
  QTest::qWait(50);
  joysticks.setPollInterval(25);
  QCOMPARE(joysticks.pollInterval(), 25);
  QTest::qWait(100);
  QVERIFY(joysticks.count() >= 0);
#else
  QSKIP("Built without SDL");
#endif
}

//--------------------------------------------------------------------------------------------------
// Keyboard joystick
//--------------------------------------------------------------------------------------------------

/**
 * @brief The keyboard joystick is listed last while enabled, announces being turned on and off
 *        once each, and reports a digit key as a button, an arrow as the POV and a held key
 *        as a moving axis. Skipped in a build without it.
 */
void tst_QJoysticks::keyboardJoystickReportsKeys()
{
#ifdef QJOYSTICKS_TEST_VIRTUAL_JOYSTICK
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  (void)backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);

  QSignalSpy enabledSpy(&joysticks, &QJoysticks::enabledChanged);
  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);
  QSignalSpy povSpy(&joysticks, &QJoysticks::povChanged);
  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);

  joysticks.setVirtualJoystickEnabled(true);
  joysticks.setVirtualJoystickEnabled(true);
  QCOMPARE(enabledSpy.count(), 1);
  QCOMPARE(enabledSpy.at(0).at(0).toBool(), true);
  QCOMPARE(joysticks.count(), 2);
  QVERIFY(!joysticks.isGamepad(1));
  QCOMPARE(joysticks.getNumAxes(1), 6);
  QCOMPARE(joysticks.getNumButtons(1), 10);
  QCOMPARE(joysticks.getPOV(1, 0), -1);

  QKeyEvent pressThree(QEvent::KeyPress, Qt::Key_3, Qt::NoModifier);
  QKeyEvent pressRight(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
  QKeyEvent releaseRight(QEvent::KeyRelease, Qt::Key_Right, Qt::NoModifier);
  QKeyEvent pressD(QEvent::KeyPress, Qt::Key_D, Qt::NoModifier);
  QKeyEvent releaseD(QEvent::KeyRelease, Qt::Key_D, Qt::NoModifier);

  QCoreApplication::sendEvent(qApp, &pressThree);
  QCOMPARE(buttonSpy.count(), 1);
  QCOMPARE(buttonSpy.at(0).at(0).toInt(), 1);
  QCOMPARE(buttonSpy.at(0).at(1).toInt(), 3);
  QVERIFY(joysticks.getButton(1, 3));

  QCoreApplication::sendEvent(qApp, &pressRight);
  QCOMPARE(joysticks.getPOV(1, 0), 90);
  QCoreApplication::sendEvent(qApp, &releaseRight);
  QCOMPARE(joysticks.getPOV(1, 0), -1);
  QCOMPARE(povSpy.count(), 2);

  QCoreApplication::sendEvent(qApp, &pressD);
  QTRY_VERIFY(joysticks.getAxis(1, 0) > 0.0);
  QCoreApplication::sendEvent(qApp, &releaseD);
  QVERIFY(joysticks.getAxis(1, 0) <= 1.0);
  QVERIFY(axisSpy.count() > 0);

  joysticks.setVirtualJoystickEnabled(false);
  QCOMPARE(enabledSpy.count(), 2);
  QCOMPARE(enabledSpy.at(1).at(0).toBool(), false);
  QCOMPARE(joysticks.count(), 1);

  QCoreApplication::sendEvent(qApp, &pressThree);
  QCOMPARE(buttonSpy.count(), 1);
#else
  QSKIP("Built without the keyboard joystick");
#endif
}

QTEST_GUILESS_MAIN(tst_QJoysticks)
#include "tst_qjoysticks.moc"
