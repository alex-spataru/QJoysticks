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

//--------------------------------------------------------------------------------------------------
// Helpers
//--------------------------------------------------------------------------------------------------

/**
 * @brief Points QSettings at a directory of the test's own, so a case that stores the blacklist
 *        neither reads nor writes the settings of whoever runs the suite.
 */
static void useSettingsIn(const QTemporaryDir& directory)
{
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
  QCoreApplication::setOrganizationName(QStringLiteral("QJoysticksTests"));
  QCoreApplication::setApplicationName(QStringLiteral("tst_qjoysticks"));
}

//--------------------------------------------------------------------------------------------------
// Suite
//--------------------------------------------------------------------------------------------------

/**
 * @brief Drives QJoysticks through the scripted backend, so every test runs with no joystick
 *        attached and no SDL event loop. The case for the shared instance is the last one:
 *        that object lives until the process ends.
 */
class tst_QJoysticks : public QObject {
  Q_OBJECT

private slots:
  void emptySystem();
  void attachRegistersDevice();
  void gamepadReportsInTheGamepadLayout();
  void rawDeviceKeepsEveryInput();
  void gamepadNamesAreTheBackendsNames();
  void missingDeviceHasNoGamepadFacts();
  void eventsUpdateState();
  void structEventsCarryTheDevice();
  void outOfRangeInputIsIgnored();
  void detachReassignsIds();
  void removedDeviceLeavesTheListFirst();
  void blacklistNeutralizesAndSilences();
  void blacklistSortsLast();
  void blacklistSurvivesReattach();
  void blacklistSurvivesLeavingSettings();
  void blacklistStaysOutOfSettingsUntilAsked();
  void lookupByGuidAndInstance();
  void rumbleReachesBackend();
  void staleEventIsDropped();
  void pollIntervalIsForwarded();
  void scriptedBackendToleratesBadInput();
  void hatAngles_data();
  void hatAngles();
  void axisValueClamps();
  void publicNamesStay_data();
  void publicNamesStay();
  void propertiesFollowTheDeviceList();
  void sdlBackendStarts();
  void keyboardJoystickReportsKeys();
  void keyboardJoystickRangeAndRest();
  void keyboardJoystickStepFollowsSensibility();
  void keyboardSettersAreInertWithoutIt();
  void sharedInstanceKeepsItsBlacklistInSettings();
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
 * @brief The gamepad queries have nothing to say about a device that does not exist or a button
 *        outside the layout, and say so instead of asserting.
 */
void tst_QJoysticks::missingDeviceHasNoGamepadFacts()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  (void)backend->attachGamepad(QStringLiteral("Pad"), QStringLiteral("g"), QStringLiteral("ps5"));

  QVERIFY(!joysticks.isGamepad(1));
  QVERIFY(!joysticks.isGamepad(-1));
  QCOMPARE(joysticks.getVendor(1), 0);
  QCOMPARE(joysticks.getProduct(1), 0);
  QVERIFY(joysticks.getType(1).isEmpty());
  QVERIFY(!joysticks.hasButton(1, 0));
  QVERIFY(joysticks.getButtonLabel(1, 0).isEmpty());

  QCOMPARE(joysticks.getVendor(0), 0);
  QCOMPARE(joysticks.getProduct(0), 0);
  QVERIFY(!joysticks.hasButton(0, -1));
  QVERIFY(joysticks.getButtonLabel(0, -1).isEmpty());
  QVERIFY(joysticks.getButtonLabel(0, kQJoysticksGamepadButtons).isEmpty());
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
 * @brief By the time countChanged() or joystickRemoved() announces a removal, the device is out
 *        of the list. A host that reads the list in either slot is never handed a pointer to a
 *        device that is about to be deleted.
 */
void tst_QJoysticks::removedDeviceLeavesTheListFirst()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int first = backend->attach(QStringLiteral("First"), QStringLiteral("g1"), 1, 1, 0);
  (void)backend->attach(QStringLiteral("Second"), QStringLiteral("g2"), 1, 1, 0);

  auto* doomed         = joysticks.getInputDevice(0);
  bool listedOnCount   = true;
  bool listedOnRemoval = true;
  int devicesOnRemoval = -1;
  int announcements    = 0;

  connect(&joysticks, &QJoysticks::countChanged, this, [&] {
    listedOnCount = joysticks.inputDevices().contains(doomed);
    ++announcements;
  });
  connect(&joysticks, &QJoysticks::joystickRemoved, this, [&] {
    listedOnRemoval  = joysticks.inputDevices().contains(doomed);
    devicesOnRemoval = joysticks.count();
  });

  QVERIFY(doomed != nullptr);
  QVERIFY(backend->detach(first));

  QCOMPARE(announcements, 1);
  QVERIFY(!listedOnCount);
  QVERIFY(!listedOnRemoval);
  QCOMPARE(devicesOnRemoval, 1);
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
 * @brief The struct signals carry the same changes as the ID signals, each with a pointer to
 *        the device, which is the one inputDevices() lists under that ID.
 */
void tst_QJoysticks::structEventsCarryTheDevice()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  (void)backend->attach(QStringLiteral("First"), QStringLiteral("g1"), 1, 1, 0);
  const int second = backend->attach(QStringLiteral("Second"), QStringLiteral("g2"), 2, 2, 1);

  const auto devices = joysticks.inputDevices();
  QCOMPARE(devices.count(), 2);
  QVERIFY(devices.at(1) == joysticks.getInputDevice(1));
  QCOMPARE(devices.at(1)->name, QStringLiteral("Second"));
  QCOMPARE(devices.at(1)->id, 1);
  QCOMPARE(devices.at(1)->instanceID, second);

  QJoystickPOVEvent pov;
  QJoystickAxisEvent axis;
  QJoystickButtonEvent button;
  connect(&joysticks, &QJoysticks::POVEvent, this, [&pov](const QJoystickPOVEvent& event) {
    pov = event;
  });
  connect(&joysticks, &QJoysticks::axisEvent, this, [&axis](const QJoystickAxisEvent& event) {
    axis = event;
  });
  connect(&joysticks, &QJoysticks::buttonEvent, this, [&button](const QJoystickButtonEvent& event) {
    button = event;
  });

  QVERIFY(backend->setAxis(second, 1, 0.5));
  QVERIFY(backend->setButton(second, 1, true));
  QVERIFY(backend->setPOV(second, 0, 180));

  QVERIFY(axis.joystick == devices.at(1));
  QCOMPARE(axis.axis, 1);
  QCOMPARE(axis.value, 0.5);
  QVERIFY(button.joystick == devices.at(1));
  QCOMPARE(button.button, 1);
  QCOMPARE(button.pressed, true);
  QVERIFY(pov.joystick == devices.at(1));
  QCOMPARE(pov.pov, 0);
  QCOMPARE(pov.angle, 180);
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
  useSettingsIn(directory);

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

/**
 * @brief An object the host constructs keeps its blacklist in memory: nothing reaches QSettings
 *        until setBlacklistPersistent(true), which writes the entries made so far, and an
 *        object constructed later finds them there once it asks for the same.
 */
void tst_QJoysticks::blacklistStaysOutOfSettingsUntilAsked()
{
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  useSettingsIn(directory);

  const auto key = QStringLiteral("Blacklisted Joysticks/Pad");

  {
    auto* backend = new ScriptedJoysticks;
    QJoysticks joysticks(backend);
    (void)backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);

    joysticks.setBlacklisted(0, true);
    QVERIFY(QSettings().allKeys().isEmpty());

    joysticks.setBlacklistPersistent(true);
    QVERIFY(joysticks.isBlacklisted(0));
    QCOMPARE(QSettings().value(key).toBool(), true);
  }

  auto* backend = new ScriptedJoysticks;
  QJoysticks restarted(backend);
  (void)backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 1, 1, 0);
  QVERIFY(!restarted.isBlacklisted(0));

  restarted.setBlacklistPersistent(true);
  QVERIFY(restarted.isBlacklisted(0));

  restarted.setBlacklisted(0, false);
  QVERIFY(QSettings().contains(key));
  QCOMPARE(QSettings().value(key).toBool(), false);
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

/**
 * @brief The scripted backend reads a shape with negative counts as empty and refuses input for
 *        a device it does not have, so a slip in a host's own test fails that test instead of
 *        crashing it.
 */
void tst_QJoysticks::scriptedBackendToleratesBadInput()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Empty"), QString(), -1, -2, -3);

  QVERIFY(joysticks.backend() == backend);
  QCOMPARE(joysticks.count(), 1);
  QCOMPARE(joysticks.getNumAxes(0), 0);
  QCOMPARE(joysticks.getNumButtons(0), 0);
  QCOMPARE(joysticks.getNumPOVs(0), 0);
  QVERIFY(joysticks.getGuid(0).isEmpty());

  QVERIFY(!backend->setAxis(instance + 1, 0, 1.0));
  QVERIFY(!backend->setButton(instance + 1, 0, true));
  QVERIFY(!backend->setPOV(instance + 1, 0, 90));
  QVERIFY(!backend->detach(instance + 1));
  QCOMPARE(joysticks.count(), 1);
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
// Public names
//--------------------------------------------------------------------------------------------------

/**
 * @brief The signals, slots and invokable getters that hosts and QML files outside this
 *        repository call by name, as the meta-object spells them.
 */
void tst_QJoysticks::publicNamesStay_data()
{
  QTest::addColumn<QByteArray>("signature");

  const char* const signatures[] = {
    "countChanged()",
    "enabledChanged(bool)",
    "POVEvent(QJoystickPOVEvent)",
    "axisEvent(QJoystickAxisEvent)",
    "buttonEvent(QJoystickButtonEvent)",
    "povChanged(int,int,int)",
    "axisChanged(int,int,qreal)",
    "buttonChanged(int,int,bool)",
    "joystickAdded(QString,QString,int)",
    "joystickRemoved(QString,QString,int)",
    "getPOV(int,int)",
    "getAxis(int,int)",
    "getButton(int,int)",
    "getNumAxes(int)",
    "getNumPOVs(int)",
    "getNumButtons(int)",
    "isBlacklisted(int)",
    "joystickExists(int)",
    "getName(int)",
    "getGuid(int)",
    "getInstanceId(int)",
    "indexOfInstance(int)",
    "indexOfGuid(QString)",
    "isGamepad(int)",
    "getVendor(int)",
    "getProduct(int)",
    "getType(int)",
    "hasButton(int,int)",
    "getButtonLabel(int,int)",
    "updateInterfaces()",
    "setPollInterval(int)",
    "setBlacklistPersistent(bool)",
    "setVirtualJoystickRange(qreal)",
    "setVirtualJoystickEnabled(bool)",
    "setVirtualJoystickAxisSensibility(qreal)",
    "setSortJoysticksByBlacklistState(bool)",
    "setBlacklisted(int,bool)",
    "rumble(int,qreal,int)",
  };

  for (const char* signature : signatures)
    QTest::newRow(signature) << QByteArray(signature);
}

/**
 * @brief Checks one row of the table: a failure means a name or a signature a host relies on
 *        was renamed, removed or lost its place in the meta-object.
 */
void tst_QJoysticks::publicNamesStay()
{
  QFETCH(QByteArray, signature);

  const auto normalized = QMetaObject::normalizedSignature(signature.constData());
  QVERIFY(QJoysticks::staticMetaObject.indexOfMethod(normalized.constData()) >= 0);
}

/**
 * @brief The properties a QML file binds to read the same list as the getters and name
 *        countChanged() as the signal that refreshes them, and a getter or a slot answers when
 *        it is called by name, the way the QML engine calls it.
 */
void tst_QJoysticks::propertiesFollowTheDeviceList()
{
  auto* backend = new ScriptedJoysticks;
  QJoysticks joysticks(backend);
  const int instance = backend->attach(QStringLiteral("Pad"), QStringLiteral("g"), 2, 1, 0);
  QVERIFY(backend->setAxis(instance, 1, 0.5));

  QCOMPARE(joysticks.property("count").toInt(), 1);
  QCOMPARE(joysticks.property("nonBlacklistedCount").toInt(), 1);
  QCOMPARE(joysticks.property("deviceNames").toStringList(), QStringList{QStringLiteral("Pad")});
  QCOMPARE(joysticks.property("available").toBool(), true);

  const auto& meta = QJoysticks::staticMetaObject;
  for (const char* name : {"count", "nonBlacklistedCount", "deviceNames"}) {
    const int index = meta.indexOfProperty(name);
    QVERIFY(index >= 0);
    QCOMPARE(meta.property(index).notifySignal().name(), QByteArray("countChanged"));
  }

  double value = 0;
  QVERIFY(QMetaObject::invokeMethod(
    &joysticks, "getAxis", Q_RETURN_ARG(double, value), Q_ARG(int, 0), Q_ARG(int, 1)));
  QCOMPARE(value, 0.5);

  QVERIFY(
    QMetaObject::invokeMethod(&joysticks, "setBlacklisted", Q_ARG(int, 0), Q_ARG(bool, true)));
  QCOMPARE(joysticks.property("nonBlacklistedCount").toInt(), 0);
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

/**
 * @brief An axis of the keyboard joystick stops at the range the host set, with the sign of the
 *        range dropped and anything above 1 read as 1, and stays there when the key is let go.
 *        A key that is no arrow leaves the POV where it is, and the 0 key returns every axis to
 *        rest. Skipped in a build without the keyboard joystick.
 */
void tst_QJoysticks::keyboardJoystickRangeAndRest()
{
#ifdef QJOYSTICKS_TEST_VIRTUAL_JOYSTICK
  QJoysticks joysticks(new ScriptedJoysticks);
  joysticks.setVirtualJoystickEnabled(true);
  QCOMPARE(joysticks.count(), 1);

  QKeyEvent pressD(QEvent::KeyPress, Qt::Key_D, Qt::NoModifier);
  QKeyEvent releaseD(QEvent::KeyRelease, Qt::Key_D, Qt::NoModifier);
  QKeyEvent pressX(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier);
  QKeyEvent pressUp(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
  QKeyEvent releaseUp(QEvent::KeyRelease, Qt::Key_Up, Qt::NoModifier);
  QKeyEvent pressZero(QEvent::KeyPress, Qt::Key_0, Qt::NoModifier);
  QKeyEvent releaseZero(QEvent::KeyRelease, Qt::Key_0, Qt::NoModifier);

  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);

  joysticks.setVirtualJoystickRange(-0.5);
  QCoreApplication::sendEvent(qApp, &pressD);
  QTRY_COMPARE(joysticks.getAxis(0, 0), 0.5);
  QCoreApplication::sendEvent(qApp, &releaseD);
  QTest::qWait(50);
  QCOMPARE(joysticks.getAxis(0, 0), 0.5);
  for (const auto& arguments : axisSpy)
    QVERIFY(arguments.at(2).toDouble() <= 0.5);

  QCoreApplication::sendEvent(qApp, &pressUp);
  QCoreApplication::sendEvent(qApp, &pressX);
  QCOMPARE(joysticks.getPOV(0, 0), 0);
  QCoreApplication::sendEvent(qApp, &releaseUp);
  QCOMPARE(joysticks.getPOV(0, 0), -1);

  QCoreApplication::sendEvent(qApp, &pressZero);
  QCOMPARE(joysticks.getAxis(0, 0), 0.0);
  QVERIFY(joysticks.getButton(0, 0));
  QCoreApplication::sendEvent(qApp, &releaseZero);
  QVERIFY(!joysticks.getButton(0, 0));

  joysticks.setVirtualJoystickRange(3.0);
  QCoreApplication::sendEvent(qApp, &pressD);
  QTRY_COMPARE(joysticks.getAxis(0, 0), 1.0);
  QCoreApplication::sendEvent(qApp, &releaseD);
#else
  QSKIP("Built without the keyboard joystick");
#endif
}

/**
 * @brief The sensibility sets how far one tick moves a held axis, which shows in the first
 *        value a key press reports. The scale is the one 1.x had, which hosts have values
 *        tuned to: 0 gives the largest step and 1 the smallest. A value outside 0 to 1 is read
 *        as the nearest end; in 1.x it ended the application. Skipped in a build without the
 *        keyboard joystick.
 */
void tst_QJoysticks::keyboardJoystickStepFollowsSensibility()
{
#ifdef QJOYSTICKS_TEST_VIRTUAL_JOYSTICK
  QJoysticks joysticks(new ScriptedJoysticks);
  joysticks.setVirtualJoystickEnabled(true);

  const auto firstStep = [&joysticks](const qreal sensibility) {
    QKeyEvent rest(QEvent::KeyPress, Qt::Key_0, Qt::NoModifier);
    QKeyEvent press(QEvent::KeyPress, Qt::Key_D, Qt::NoModifier);
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_D, Qt::NoModifier);

    joysticks.setVirtualJoystickAxisSensibility(sensibility);
    QCoreApplication::sendEvent(qApp, &rest);

    QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);
    QCoreApplication::sendEvent(qApp, &press);
    const bool moved = axisSpy.wait(2000);
    QCoreApplication::sendEvent(qApp, &release);
    return moved ? axisSpy.at(0).at(2).toDouble() : 0.0;
  };

  const double atZero = firstStep(0.0);
  const double atOne  = firstStep(1.0);

  QVERIFY(atZero > 0.0);
  QVERIFY(atOne > 0.0);
  QVERIFY(atOne < atZero);
  QCOMPARE(firstStep(-3.0), atZero);
  QCOMPARE(firstStep(5.0), atOne);
#else
  QSKIP("Built without the keyboard joystick");
#endif
}

/**
 * @brief In a build without the keyboard joystick its three setters do nothing: no device is
 *        added and nothing is announced. Skipped in a build that has it.
 */
void tst_QJoysticks::keyboardSettersAreInertWithoutIt()
{
#ifndef QJOYSTICKS_TEST_VIRTUAL_JOYSTICK
  QJoysticks joysticks(new ScriptedJoysticks);
  QSignalSpy countSpy(&joysticks, &QJoysticks::countChanged);
  QSignalSpy enabledSpy(&joysticks, &QJoysticks::enabledChanged);

  joysticks.setVirtualJoystickEnabled(true);
  joysticks.setVirtualJoystickRange(0.5);
  joysticks.setVirtualJoystickAxisSensibility(0.5);

  QCOMPARE(joysticks.count(), 0);
  QCOMPARE(countSpy.count(), 0);
  QCOMPARE(enabledSpy.count(), 0);
  QVERIFY(joysticks.virtualJoystick() == nullptr);
#else
  QSKIP("Built with the keyboard joystick");
#endif
}

//--------------------------------------------------------------------------------------------------
// Shared instance
//--------------------------------------------------------------------------------------------------

/**
 * @brief getInstance() keeps its 1.x behaviour: one object for the whole process, on the SDL
 *        backend when there is one, with its blacklist in QSettings. Where the keyboard
 *        joystick is built it is the device that gets blacklisted, and the entry is read back
 *        from QSettings. The object outlives the temporary directory, so the case leaves it
 *        idle and with its blacklist back in memory, where a later getInstance() leaves it:
 *        the default is given once, not forced on every call.
 */
void tst_QJoysticks::sharedInstanceKeepsItsBlacklistInSettings()
{
  QTemporaryDir directory;
  QVERIFY(directory.isValid());
  useSettingsIn(directory);

  auto* shared = QJoysticks::getInstance();
  QVERIFY(shared != nullptr);
  QVERIFY(QJoysticks::getInstance() == shared);
  QVERIFY(shared->blacklistPersistent());

#ifdef QJOYSTICKS_TEST_SDL
  QVERIFY(shared->sdlJoysticks() != nullptr);
  QVERIFY(shared->backend() != nullptr);
#else
  QVERIFY(shared->backend() == nullptr);
  QVERIFY(!shared->available());
#endif

  shared->setPollInterval(0);

#ifdef QJOYSTICKS_TEST_VIRTUAL_JOYSTICK
  shared->setVirtualJoystickEnabled(true);
  const int keyboard = shared->count() - 1;
  const QString key  = QStringLiteral("Blacklisted Joysticks/") + shared->getName(keyboard);

  shared->setBlacklisted(keyboard, true);
  QCOMPARE(QSettings().value(key).toBool(), true);

  shared->setBlacklisted(keyboard, false);
  QVERIFY(QSettings().contains(key));
  QCOMPARE(QSettings().value(key).toBool(), false);
  shared->setVirtualJoystickEnabled(false);
#endif

  shared->setBlacklistPersistent(false);
  QVERIFY(!shared->blacklistPersistent());
  QVERIFY(QJoysticks::getInstance() == shared);
  QVERIFY(!shared->blacklistPersistent());
}

QTEST_GUILESS_MAIN(tst_QJoysticks)
#include "tst_qjoysticks.moc"
