/*
 * Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <QJoysticks/JoysticksCommon.h>
#include <QList>
#include <QObject>
#include <QTimer>

class QKeyEvent;

/**
 * @brief A joystick played on the keyboard, for an application with no device attached.
 *
 * While enabled, it watches the key events of the whole application and reports them as one
 * joystick with six axes, ten buttons and one POV:
 *
 *   A/D, S/W   axes 0 and 1 (left stick)      J/L, K/I   axes 4 and 5 (right stick)
 *   Q/E        axis 2 (left trigger)          U/O        axis 3 (right trigger)
 *   arrows     the POV                        0 to 9     the buttons; 0 also rests every axis
 *
 * A held key moves its axis a step on every tick of a timer, so an axis travels instead of
 * jumping to its end, and it stays where it was left when the key is released. The device is
 * an ordinary joystick, not a gamepad, and QJoysticks always lists it last.
 */
class VirtualJoystick : public QObject {
  Q_OBJECT

signals:
  void enabledChanged();
  void povEvent(const QJoystickPOVEvent& event);
  void axisEvent(const QJoystickAxisEvent& event);
  void buttonEvent(const QJoystickButtonEvent& event);

public:
  explicit VirtualJoystick(QObject* parent = nullptr);

  [[nodiscard]] qreal axisRange() const;
  [[nodiscard]] bool joystickEnabled() const;
  [[nodiscard]] QJoystickDevice* joystick();

public slots:
  void setJoystickID(const int id);
  void setAxisRange(const qreal range);
  void setJoystickEnabled(const bool enabled);
  void setAxisSensibility(const qreal sensibility);

protected:
  [[nodiscard]] bool eventFilter(QObject* object, QEvent* event) override;

private slots:
  void updateAxis();
  void readAxes(const int key, const bool pressed);
  void readPOVs(const int key, const bool pressed);
  void readButtons(const int key, const bool pressed);
  void processKeyEvent(QKeyEvent* event, const bool pressed);

private:
  void resetAllAxes();
  void changeAxisValue(const int axis);

private:
  bool m_joystickEnabled;
  int m_axisStep;
  qreal m_axisRange;

  QTimer m_timer;
  QJoystickDevice m_joystick;

  QList<int> m_axisValue;
  QList<int> m_axisDirection;
};
