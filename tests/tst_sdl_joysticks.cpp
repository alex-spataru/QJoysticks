/*
 * Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include <QJoysticks.h>

#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <SDL3/SDL.h>

//--------------------------------------------------------------------------------------------------
// Constants
//--------------------------------------------------------------------------------------------------

static constexpr int kVendor       = 0x1209;
static constexpr int kProduct      = 0x7001;
static constexpr char kPadName[]   = "QJoysticks test pad";
static constexpr char kStickName[] = "QJoysticks test stick";
static constexpr char kOtherName[] = "QJoysticks other stick";

namespace {

/**
 * @brief What the rumble callback of a virtual device was asked for, and how many times.
 */
struct RumbleLog {
  int calls = 0;
  int low   = 0;
  int high  = 0;
};

}  // namespace

//--------------------------------------------------------------------------------------------------
// Virtual devices
//--------------------------------------------------------------------------------------------------

/**
 * @brief The rumble callback SDL calls for a virtual device: writes the request to the
 *        RumbleLog the device was described with.
 */
[[nodiscard]] static bool SDLCALL recordRumble(void* userdata, Uint16 low, Uint16 high)
{
  auto* log = static_cast<RumbleLog*>(userdata);
  ++log->calls;
  log->low  = low;
  log->high = high;
  return true;
}

/**
 * @brief Describes a device for SDL's virtual joystick driver. SDL maps a device of type
 *        SDL_JOYSTICK_TYPE_GAMEPAD as a gamepad; one of any other type stays a plain joystick.
 */
[[nodiscard]] static SDL_VirtualJoystickDesc describe(
  const char* name, const SDL_JoystickType type, const int axes, const int buttons, const int hats)
{
  SDL_VirtualJoystickDesc description;
  SDL_INIT_INTERFACE(&description);
  description.type     = static_cast<Uint16>(type);
  description.name     = name;
  description.naxes    = static_cast<Uint16>(axes);
  description.nbuttons = static_cast<Uint16>(buttons);
  description.nhats    = static_cast<Uint16>(hats);
  return description;
}

/**
 * @brief Plugs a described device in and returns its instance ID, or 0 when SDL refused it.
 */
[[nodiscard]] static int plugIn(const SDL_VirtualJoystickDesc& description)
{
  return static_cast<int>(SDL_AttachVirtualJoystick(&description));
}

/**
 * @brief Unplugs a device plugIn() returned.
 */
[[nodiscard]] static bool unplug(const int instance)
{
  return SDL_DetachVirtualJoystick(static_cast<SDL_JoystickID>(instance));
}

/**
 * @brief Returns the SDL handle the backend opened for a device, through which its inputs are
 *        set, or nullptr while the backend has not seen the device yet.
 */
[[nodiscard]] static SDL_Joystick* handleOf(const int instance)
{
  return SDL_GetJoystickFromID(static_cast<SDL_JoystickID>(instance));
}

/**
 * @brief Returns the emissions of a spy whose argument at @p column is @p value. The machine
 *        that runs the suite may have joysticks of its own attached: this picks the events of
 *        one device out of theirs.
 */
[[nodiscard]] static QList<QVariantList> emissionsWith(const QSignalSpy& spy,
                                                       const int column,
                                                       const int value)
{
  QList<QVariantList> matching;
  for (const auto& arguments : spy)
    if (arguments.at(column).toInt() == value)
      matching.append(arguments);

  return matching;
}

//--------------------------------------------------------------------------------------------------
// Suite
//--------------------------------------------------------------------------------------------------

/**
 * @brief Drives the SDL backend with SDL's virtual joystick driver, so hot-plug, the two
 *        layouts and rumble are checked from SDL's event queue up with no hardware attached.
 *
 * The executable is built from the library's sources next to one SDL3, not linked to the
 * library: a shared QJoysticks hides its SDL, and a test with an SDL of its own would attach
 * devices the library never sees. Every case finds its device by instance ID and reads only
 * that device's events. The case for the shared instance is the last one: that object lives
 * until the process ends and would drain the event queue under the others.
 */
class tst_SDL_Joysticks : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void deviceIsAnnouncedWithItsIdentity();
  void rawInputsKeepTheirNumbers();
  void gamepadInputsArriveOnceUnderLayoutNumbers();
  void twoDevicesKeepTheirOwnEvents();
  void rumbleReachesTheDevice();
  void idleBackendSeesNothing();
  void sharedInstanceBlacklistsFromSettings();
};

/**
 * @brief Skips the whole suite on a machine where SDL cannot start its gamepad subsystem, and
 *        against an SDL built without the virtual joystick driver.
 */
void tst_SDL_Joysticks::initTestCase()
{
  QJoysticks probe;
  if (!probe.available())
    QSKIP("SDL could not start the gamepad subsystem on this machine");

  if (plugIn(describe(kStickName, SDL_JOYSTICK_TYPE_UNKNOWN, 1, 1, 0)) == 0)
    QSKIP("This SDL was built without its virtual joystick driver");
}

//--------------------------------------------------------------------------------------------------
// Hot-plug
//--------------------------------------------------------------------------------------------------

/**
 * @brief A device plugged in is listed with its name, GUID, USB ids and shape and announced
 *        with joystickAdded(); unplugged, it leaves the list and joystickRemoved() names it.
 */
void tst_SDL_Joysticks::deviceIsAnnouncedWithItsIdentity()
{
  QJoysticks joysticks;
  QSignalSpy addedSpy(&joysticks, &QJoysticks::joystickAdded);
  QSignalSpy removedSpy(&joysticks, &QJoysticks::joystickRemoved);

  auto description       = describe(kStickName, SDL_JOYSTICK_TYPE_FLIGHT_STICK, 3, 5, 1);
  description.vendor_id  = static_cast<Uint16>(kVendor);
  description.product_id = static_cast<Uint16>(kProduct);

  const int instance = plugIn(description);
  QVERIFY(instance != 0);
  QTRY_VERIFY(joysticks.indexOfInstance(instance) >= 0);

  const int js    = joysticks.indexOfInstance(instance);
  const auto name = QString::fromLatin1(kStickName);
  const auto guid = joysticks.getGuid(js);

  QCOMPARE(joysticks.getName(js), name);
  QCOMPARE(joysticks.getInstanceId(js), instance);
  QCOMPARE(guid.length(), 32);
  QVERIFY(joysticks.indexOfGuid(guid) >= 0);
  QCOMPARE(joysticks.getVendor(js), kVendor);
  QCOMPARE(joysticks.getProduct(js), kProduct);
  QVERIFY(joysticks.deviceNames().contains(name));

  QVERIFY(!joysticks.isGamepad(js));
  QVERIFY(joysticks.getType(js).isEmpty());
  QCOMPARE(joysticks.getNumAxes(js), 3);
  QCOMPARE(joysticks.getNumButtons(js), 5);
  QCOMPARE(joysticks.getNumPOVs(js), 1);
  QCOMPARE(joysticks.getAxis(js, 0), 0.0);
  QCOMPARE(joysticks.getPOV(js, 0), -1);
  QVERIFY(joysticks.hasButton(js, 4));
  QVERIFY(!joysticks.hasButton(js, 5));
  QVERIFY(joysticks.getButtonLabel(js, 0).isEmpty());

  const auto added = emissionsWith(addedSpy, 2, instance);
  QCOMPARE(added.count(), 1);
  QCOMPARE(added.at(0).at(0).toString(), guid);
  QCOMPARE(added.at(0).at(1).toString(), name);

  QVERIFY(unplug(instance));
  QTRY_COMPARE(joysticks.indexOfInstance(instance), -1);
  QVERIFY(!joysticks.deviceNames().contains(name));

  const auto removed = emissionsWith(removedSpy, 2, instance);
  QCOMPARE(removed.count(), 1);
  QCOMPARE(removed.at(0).at(0).toString(), guid);
  QCOMPARE(removed.at(0).at(1).toString(), name);
}

/**
 * @brief Two joysticks of different shapes keep their own shape and their own events, and when
 *        the first is unplugged the second moves up one ID with its state and goes on
 *        reporting under the new one.
 */
void tst_SDL_Joysticks::twoDevicesKeepTheirOwnEvents()
{
  QJoysticks joysticks;
  const int first  = plugIn(describe(kStickName, SDL_JOYSTICK_TYPE_UNKNOWN, 2, 1, 0));
  const int second = plugIn(describe(kOtherName, SDL_JOYSTICK_TYPE_UNKNOWN, 1, 1, 0));
  QVERIFY(first != 0);
  QVERIFY(second != 0);
  QTRY_VERIFY(joysticks.indexOfInstance(second) >= 0);

  const int upper = joysticks.indexOfInstance(first);
  const int lower = joysticks.indexOfInstance(second);
  QVERIFY(upper >= 0);
  QCOMPARE(lower, upper + 1);
  QCOMPARE(joysticks.getNumAxes(upper), 2);
  QCOMPARE(joysticks.getNumAxes(lower), 1);

  QVERIFY(SDL_SetJoystickVirtualButton(handleOf(second), 0, true));
  QTRY_VERIFY(joysticks.getButton(lower, 0));
  QVERIFY(!joysticks.getButton(upper, 0));

  QVERIFY(unplug(first));
  QTRY_COMPARE(joysticks.indexOfInstance(first), -1);
  QCOMPARE(joysticks.indexOfInstance(second), upper);
  QCOMPARE(joysticks.getName(upper), QString::fromLatin1(kOtherName));
  QCOMPARE(joysticks.getNumAxes(upper), 1);
  QVERIFY(joysticks.getButton(upper, 0));

  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);
  QVERIFY(SDL_SetJoystickVirtualButton(handleOf(second), 0, false));
  QTRY_VERIFY(!joysticks.getButton(upper, 0));

  const auto released = emissionsWith(buttonSpy, 0, upper);
  QCOMPARE(released.count(), 1);
  QCOMPARE(released.at(0).at(1).toInt(), 0);
  QCOMPARE(released.at(0).at(2).toBool(), false);
}

//--------------------------------------------------------------------------------------------------
// Layouts
//--------------------------------------------------------------------------------------------------

/**
 * @brief A joystick that is not a gamepad reports each input under the number its driver gave
 *        it: a raw axis reading at either end of its range, a button once per change and a
 *        hat as an angle.
 */
void tst_SDL_Joysticks::rawInputsKeepTheirNumbers()
{
  QJoysticks joysticks;
  const int instance = plugIn(describe(kStickName, SDL_JOYSTICK_TYPE_FLIGHT_STICK, 4, 6, 1));
  QVERIFY(instance != 0);
  QTRY_VERIFY(joysticks.indexOfInstance(instance) >= 0);

  const int js = joysticks.indexOfInstance(instance);
  auto* stick  = handleOf(instance);
  QVERIFY(stick != nullptr);

  QSignalSpy povSpy(&joysticks, &QJoysticks::povChanged);
  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);
  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);

  QVERIFY(SDL_SetJoystickVirtualAxis(stick, 3, SDL_JOYSTICK_AXIS_MAX));
  QVERIFY(SDL_SetJoystickVirtualAxis(stick, 2, SDL_JOYSTICK_AXIS_MIN));
  QVERIFY(SDL_SetJoystickVirtualButton(stick, 5, true));
  QVERIFY(SDL_SetJoystickVirtualHat(stick, 0, SDL_HAT_RIGHTUP));

  QTRY_COMPARE(joysticks.getPOV(js, 0), 45);
  QCOMPARE(joysticks.getAxis(js, 3), 1.0);
  QCOMPARE(joysticks.getAxis(js, 2), -1.0);
  QCOMPARE(joysticks.getAxis(js, 0), 0.0);
  QVERIFY(joysticks.getButton(js, 5));
  QVERIFY(!joysticks.getButton(js, 4));

  const auto buttons = emissionsWith(buttonSpy, 0, js);
  QCOMPARE(buttons.count(), 1);
  QCOMPARE(buttons.at(0).at(1).toInt(), 5);
  QCOMPARE(buttons.at(0).at(2).toBool(), true);

  const auto povs = emissionsWith(povSpy, 0, js);
  QCOMPARE(povs.count(), 1);
  QCOMPARE(povs.at(0).at(1).toInt(), 0);
  QCOMPARE(povs.at(0).at(2).toInt(), 45);

  const auto axes = emissionsWith(axisSpy, 0, js);
  QVERIFY(!axes.isEmpty());
  for (const auto& arguments : axes)
    QVERIFY(arguments.at(1).toInt() >= 0 && arguments.at(1).toInt() < 4);

  QVERIFY(SDL_SetJoystickVirtualButton(stick, 5, false));
  QVERIFY(SDL_SetJoystickVirtualHat(stick, 0, SDL_HAT_CENTERED));
  QTRY_COMPARE(joysticks.getPOV(js, 0), -1);
  QVERIFY(!joysticks.getButton(js, 5));
}

/**
 * @brief A gamepad reports in the gamepad layout whatever its driver numbers are. The pad here
 *        has two driver buttons, the second of which is D-pad up: it arrives once, as button
 *        11, and nothing arrives under the driver's number 1. The triggers rest at 0 and never
 *        read negative, which they would if the raw axis were reported too.
 */
void tst_SDL_Joysticks::gamepadInputsArriveOnceUnderLayoutNumbers()
{
  QJoysticks joysticks;
  auto description = describe(kPadName, SDL_JOYSTICK_TYPE_GAMEPAD, kQJoysticksGamepadAxes, 2, 0);
  description.button_mask = (1u << SDL_GAMEPAD_BUTTON_SOUTH) | (1u << SDL_GAMEPAD_BUTTON_DPAD_UP);

  const int instance = plugIn(description);
  QVERIFY(instance != 0);
  QTRY_VERIFY(joysticks.indexOfInstance(instance) >= 0);

  const int js = joysticks.indexOfInstance(instance);
  auto* pad    = handleOf(instance);
  QVERIFY(pad != nullptr);

  QVERIFY(joysticks.isGamepad(js));
  QCOMPARE(joysticks.getType(js), QStringLiteral("standard"));
  QCOMPARE(joysticks.getNumAxes(js), kQJoysticksGamepadAxes);
  QCOMPARE(joysticks.getNumButtons(js), kQJoysticksGamepadButtons);
  QCOMPARE(joysticks.getNumPOVs(js), 0);
  QVERIFY(joysticks.hasButton(js, SDL_GAMEPAD_BUTTON_SOUTH));
  QVERIFY(joysticks.hasButton(js, SDL_GAMEPAD_BUTTON_DPAD_UP));
  QVERIFY(!joysticks.hasButton(js, SDL_GAMEPAD_BUTTON_EAST));
  QCOMPARE(joysticks.getButtonLabel(js, SDL_GAMEPAD_BUTTON_SOUTH), QStringLiteral("A"));
  QVERIFY(joysticks.getButtonLabel(js, SDL_GAMEPAD_BUTTON_DPAD_UP).isEmpty());

  QSignalSpy axisSpy(&joysticks, &QJoysticks::axisChanged);
  QSignalSpy buttonSpy(&joysticks, &QJoysticks::buttonChanged);

  QVERIFY(SDL_SetJoystickVirtualButton(pad, 1, true));
  QTRY_VERIFY(joysticks.getButton(js, SDL_GAMEPAD_BUTTON_DPAD_UP));
  QVERIFY(!joysticks.getButton(js, 1));

  const auto buttons = emissionsWith(buttonSpy, 0, js);
  QCOMPARE(buttons.count(), 1);
  QCOMPARE(buttons.at(0).at(1).toInt(), static_cast<int>(SDL_GAMEPAD_BUTTON_DPAD_UP));
  QCOMPARE(buttons.at(0).at(2).toBool(), true);

  QVERIFY(SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MAX));
  QTRY_COMPARE(joysticks.getAxis(js, SDL_GAMEPAD_AXIS_LEFTX), 1.0);
  QCOMPARE(joysticks.getAxis(js, SDL_GAMEPAD_AXIS_LEFT_TRIGGER), 0.0);
  QCOMPARE(joysticks.getAxis(js, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), 0.0);

  QVERIFY(SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MIN));
  QVERIFY(SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MAX));
  QTRY_COMPARE(joysticks.getAxis(js, SDL_GAMEPAD_AXIS_LEFT_TRIGGER), 1.0);
  QCOMPARE(joysticks.getAxis(js, SDL_GAMEPAD_AXIS_LEFTX), -1.0);

  const auto axes = emissionsWith(axisSpy, 0, js);
  QVERIFY(!axes.isEmpty());
  for (const auto& arguments : axes)
    QVERIFY(arguments.at(1).toInt() < SDL_GAMEPAD_AXIS_LEFT_TRIGGER
            || arguments.at(2).toDouble() >= 0.0);
}

//--------------------------------------------------------------------------------------------------
// Backend pass-through
//--------------------------------------------------------------------------------------------------

/**
 * @brief A rumble request reaches the device on both motors, with a strength above 1 read as 1
 *        and a strength in between scaled to SDL's 16 bits, and a blacklisted device is left
 *        alone. The log is declared first: SDL stops the rumble when the device is closed.
 */
void tst_SDL_Joysticks::rumbleReachesTheDevice()
{
  RumbleLog log;
  QJoysticks joysticks;

  auto description     = describe(kStickName, SDL_JOYSTICK_TYPE_UNKNOWN, 2, 2, 0);
  description.userdata = &log;
  description.Rumble   = recordRumble;

  const int instance = plugIn(description);
  QVERIFY(instance != 0);
  QTRY_VERIFY(joysticks.indexOfInstance(instance) >= 0);
  const int js = joysticks.indexOfInstance(instance);

  joysticks.rumble(js, 7.0, 100);
  QCOMPARE(log.calls, 1);
  QCOMPARE(log.low, 0xFFFF);
  QCOMPARE(log.high, 0xFFFF);

  joysticks.rumble(js, 0.5, 100);
  QCOMPARE(log.calls, 2);
  QCOMPARE(log.low, 0x7FFF);
  QCOMPARE(log.high, 0x7FFF);

  joysticks.setBlacklisted(js, true);
  const int before = log.calls;
  joysticks.rumble(joysticks.indexOfInstance(instance), 0.25, 100);
  QCOMPARE(log.calls, before);
}

/**
 * @brief A poll interval of 0 idles the backend: a device plugged in meanwhile is not seen
 *        until polling is turned back on, and then it is.
 */
void tst_SDL_Joysticks::idleBackendSeesNothing()
{
  QJoysticks joysticks;
  joysticks.setPollInterval(0);

  const int instance = plugIn(describe(kStickName, SDL_JOYSTICK_TYPE_UNKNOWN, 1, 1, 0));
  QVERIFY(instance != 0);
  QTest::qWait(100);
  QCOMPARE(joysticks.indexOfInstance(instance), -1);

  joysticks.setPollInterval(5);
  QCOMPARE(joysticks.pollInterval(), 5);
  QTRY_VERIFY(joysticks.indexOfInstance(instance) >= 0);
}

//--------------------------------------------------------------------------------------------------
// Shared instance
//--------------------------------------------------------------------------------------------------

/**
 * @brief getInstance() keeps its 1.x behaviour with a real backend under it: one object, on
 *        SDL, whose blacklist is QSettings. A device QSettings already lists comes up
 *        blacklisted, and enabling it is written back. QSettings is pointed at a temporary
 *        directory first, and the object, which outlives it, is left idle with its blacklist
 *        back in memory.
 */
void tst_SDL_Joysticks::sharedInstanceBlacklistsFromSettings()
{
  QTemporaryDir directory;
  QVERIFY(directory.isValid());

  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
  QCoreApplication::setOrganizationName(QStringLiteral("QJoysticksTests"));
  QCoreApplication::setApplicationName(QStringLiteral("tst_sdl_joysticks"));

  const QString key = QStringLiteral("Blacklisted Joysticks/") + QString::fromLatin1(kStickName);

  {
    QSettings stored;
    stored.setValue(key, true);
  }

  auto* shared = QJoysticks::getInstance();
  QVERIFY(QJoysticks::getInstance() == shared);
  QVERIFY(shared->blacklistPersistent());
  QVERIFY(shared->sdlJoysticks() != nullptr);
  QVERIFY(shared->available());

  const int instance = plugIn(describe(kStickName, SDL_JOYSTICK_TYPE_UNKNOWN, 1, 1, 0));
  QVERIFY(instance != 0);
  QTRY_VERIFY(shared->indexOfInstance(instance) >= 0);
  QVERIFY(shared->isBlacklisted(shared->indexOfInstance(instance)));

  shared->setBlacklisted(shared->indexOfInstance(instance), false);
  QVERIFY(!shared->isBlacklisted(shared->indexOfInstance(instance)));
  QCOMPARE(QSettings().value(key).toBool(), false);

  QVERIFY(unplug(instance));
  QTRY_COMPARE(shared->indexOfInstance(instance), -1);

  shared->setPollInterval(0);
  shared->setBlacklistPersistent(false);
  QVERIFY(!shared->blacklistPersistent());
}

QTEST_GUILESS_MAIN(tst_SDL_Joysticks)
#include "tst_sdl_joysticks.moc"
