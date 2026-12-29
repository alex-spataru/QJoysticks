/*
 * Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include <QCoreApplication>
#include <QJoysticks/VirtualJoystick.h>
#include <QKeyEvent>

//--------------------------------------------------------------------------------------------------
// Constants
//--------------------------------------------------------------------------------------------------

static constexpr int kButtonCount    = 10;
static constexpr int kAxisMaximum    = 32767;
static constexpr int kAxisMinimum    = -32767;
static constexpr int kStepMinimum    = 50;
static constexpr int kStepMaximum    = 1000;
static constexpr int kAxisIntervalMs = 10;

namespace {

/**
 * @brief The two keys that move one axis: the first towards -1, the second towards 1.
 */
struct AxisKeys {
  int decrease;
  int increase;
};

}  // namespace

static constexpr AxisKeys kAxisKeys[] = {
  {Qt::Key_A, Qt::Key_D},
  {Qt::Key_S, Qt::Key_W},
  {Qt::Key_Q, Qt::Key_E},
  {Qt::Key_U, Qt::Key_O},
  {Qt::Key_J, Qt::Key_L},
  {Qt::Key_K, Qt::Key_I},
};

static constexpr int kAxisCount = static_cast<int>(sizeof(kAxisKeys) / sizeof(kAxisKeys[0]));

/**
 * @brief The POV angle an arrow key stands for, or -1 for any other key.
 */
[[nodiscard]] static int arrowAngle(const int key)
{
  switch (key) {
    case Qt::Key_Up:
      return 0;
    case Qt::Key_Right:
      return 90;
    case Qt::Key_Down:
      return 180;
    case Qt::Key_Left:
      return 270;
    default:
      return -1;
  }
}

//--------------------------------------------------------------------------------------------------
// Constructor
//--------------------------------------------------------------------------------------------------

/**
 * @brief Builds the device at rest and disabled: six axes at 0, ten buttons released and one
 *        centered POV. The axis step gets a value here, before the first key is held.
 */
VirtualJoystick::VirtualJoystick(QObject* parent)
  : QObject(parent), m_joystickEnabled(false), m_axisStep(0), m_axisRange(1)
{
  m_joystick.name    = tr("Virtual Joystick");
  m_joystick.povs    = QList<int>(1, -1);
  m_joystick.axes    = QList<double>(kAxisCount, 0.0);
  m_joystick.buttons = QList<bool>(kButtonCount, false);

  m_axisValue     = QList<int>(kAxisCount, 0);
  m_axisDirection = QList<int>(kAxisCount, 0);

  connect(&m_timer, &QTimer::timeout, this, &VirtualJoystick::updateAxis);

  setAxisSensibility(0.5);
}

//--------------------------------------------------------------------------------------------------
// State
//--------------------------------------------------------------------------------------------------

/**
 * @brief Returns how far an axis travels, from 0 to 1: at 0.8 the axes report -0.8 to 0.8.
 */
qreal VirtualJoystick::axisRange() const
{
  return m_axisRange;
}

/**
 * @brief Returns true while the keyboard is read as a joystick.
 */
bool VirtualJoystick::joystickEnabled() const
{
  return m_joystickEnabled;
}

/**
 * @brief Returns the device, which lives as long as this object. A caller may change its
 *        shape (more buttons, say) before the device is registered.
 */
QJoystickDevice* VirtualJoystick::joystick()
{
  return &m_joystick;
}

//--------------------------------------------------------------------------------------------------
// Configuration
//--------------------------------------------------------------------------------------------------

/**
 * @brief Sets the position of the device in the QJoysticks list, which reassigns it whenever
 *        the list changes.
 */
void VirtualJoystick::setJoystickID(const int id)
{
  m_joystick.id = id;
}

/**
 * @brief Changes how far an axis travels. The sign is dropped and anything above 1 is 1.
 */
void VirtualJoystick::setAxisRange(const qreal range)
{
  m_axisRange = qMin<qreal>(qAbs(range), 1.0);
}

/**
 * @brief Starts or stops reading the keyboard, and reports it only when that is a change. The
 *        key events are taken from the application object, so they arrive whichever window has
 *        the focus; with no application object there is nothing to watch and the joystick
 *        stays silent instead of crashing.
 */
void VirtualJoystick::setJoystickEnabled(const bool enabled)
{
  if (m_joystickEnabled == enabled)
    return;

  auto* application = QCoreApplication::instance();
  if (application && enabled)
    application->installEventFilter(this);

  if (application && !enabled)
    application->removeEventFilter(this);

  if (enabled)
    m_timer.start(kAxisIntervalMs);
  else
    m_timer.stop();

  m_joystickEnabled = enabled;
  Q_EMIT enabledChanged();
}

/**
 * @brief Changes how far one tick moves an axis whose key is held, from 0 (the largest step, so
 *        the axis crosses its travel fastest) to 1 (the smallest step, for the finest control
 *        and the slowest axis). That is the scale 1.x had, and hosts have values tuned to it.
 *        A value outside that range is brought to the nearest end: a library never ends the
 *        application that uses it.
 */
void VirtualJoystick::setAxisSensibility(const qreal sensibility)
{
  const qreal bounded = qBound<qreal>(0.0, sensibility, 1.0);
  m_axisStep          = kStepMaximum - static_cast<int>((kStepMaximum - kStepMinimum) * bounded);
}

//--------------------------------------------------------------------------------------------------
// Keyboard
//--------------------------------------------------------------------------------------------------

/**
 * @brief Watches every key press and release of the application. The event is never consumed:
 *        the application still gets its keys.
 */
bool VirtualJoystick::eventFilter(QObject* object, QEvent* event)
{
  Q_UNUSED(object);

  if (event->type() == QEvent::KeyPress)
    processKeyEvent(static_cast<QKeyEvent*>(event), true);
  else if (event->type() == QEvent::KeyRelease)
    processKeyEvent(static_cast<QKeyEvent*>(event), false);

  return false;
}

/**
 * @brief Hands one key change to the POV, the axes and the buttons; each takes the keys it
 *        knows and ignores the rest.
 */
void VirtualJoystick::processKeyEvent(QKeyEvent* event, const bool pressed)
{
  if (!joystickEnabled())
    return;

  readPOVs(event->key(), pressed);
  readAxes(event->key(), pressed);
  readButtons(event->key(), pressed);
}

/**
 * @brief Records which way a key pushes its axis. Nothing is reported here: updateAxis()
 *        moves the axis while the key is held. Releasing either key of an axis stops it.
 */
void VirtualJoystick::readAxes(const int key, const bool pressed)
{
  for (int axis = 0; axis < kAxisCount; ++axis)
    if (key == kAxisKeys[axis].decrease)
      m_axisDirection[axis] = pressed ? -1 : 0;
    else if (key == kAxisKeys[axis].increase)
      m_axisDirection[axis] = pressed ? 1 : 0;
}

/**
 * @brief Reports the POV at the angle of a pressed arrow key and centered (-1) when an arrow
 *        is released. Any other key leaves the POV where it is.
 */
void VirtualJoystick::readPOVs(const int key, const bool pressed)
{
  const int angle = arrowAngle(key);
  if (angle < 0 || !joystickEnabled())
    return;

  QJoystickPOVEvent event;
  event.pov      = 0;
  event.angle    = pressed ? angle : -1;
  event.joystick = joystick();

  Q_EMIT povEvent(event);
}

/**
 * @brief Reports a digit key as the button of the same number. The 0 key also returns every
 *        axis to rest, on its press and on its release.
 */
void VirtualJoystick::readButtons(const int key, const bool pressed)
{
  if (key < Qt::Key_0 || key > Qt::Key_9)
    return;

  if (key == Qt::Key_0)
    resetAllAxes();

  if (!joystickEnabled())
    return;

  QJoystickButtonEvent event;
  event.button   = key - Qt::Key_0;
  event.pressed  = pressed;
  event.joystick = joystick();

  Q_EMIT buttonEvent(event);
}

//--------------------------------------------------------------------------------------------------
// Axes
//--------------------------------------------------------------------------------------------------

/**
 * @brief Moves every axis whose key is held, once per timer tick.
 */
void VirtualJoystick::updateAxis()
{
  for (int axis = 0; axis < kAxisCount; ++axis)
    changeAxisValue(axis);
}

/**
 * @brief Moves one axis a step in the direction its key is held, stopping at the end of its
 *        travel, and reports the new value scaled to the axis range. An axis whose keys are
 *        up is left alone and reports nothing.
 */
void VirtualJoystick::changeAxisValue(const int axis)
{
  const int direction = m_axisDirection.at(axis);
  if (direction == 0)
    return;

  const int moved   = m_axisValue.at(axis) + direction * m_axisStep;
  m_axisValue[axis] = qBound(kAxisMinimum, moved, kAxisMaximum);

  QJoystickAxisEvent event;
  event.axis     = axis;
  event.value    = m_axisRange * static_cast<qreal>(m_axisValue.at(axis)) / kAxisMaximum;
  event.joystick = joystick();

  Q_EMIT axisEvent(event);
}

/**
 * @brief Returns every axis to 0 and reports each one, so a reader sees the device at rest.
 */
void VirtualJoystick::resetAllAxes()
{
  for (int axis = 0; axis < kAxisCount; ++axis) {
    m_axisValue[axis] = 0;

    QJoystickAxisEvent event;
    event.axis     = axis;
    event.value    = 0;
    event.joystick = joystick();

    Q_EMIT axisEvent(event);
  }
}
