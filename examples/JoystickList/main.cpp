/*
 * Copyright (c) 2015-2026 Alex Spataru <alex_spataru@outlook.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include <QJoysticks.h>

#include <QApplication>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStyleFactory>

/**
 * @brief Gives the application the Fusion style with a dark palette, so the example looks the
 *        same on every desktop.
 */
static void configureDarkStyle()
{
  QPalette palette;
  palette.setColor(QPalette::Text, Qt::white);
  palette.setColor(QPalette::BrightText, Qt::red);
  palette.setColor(QPalette::WindowText, Qt::white);
  palette.setColor(QPalette::ButtonText, Qt::white);
  palette.setColor(QPalette::ToolTipBase, Qt::white);
  palette.setColor(QPalette::ToolTipText, Qt::white);
  palette.setColor(QPalette::HighlightedText, Qt::black);
  palette.setColor(QPalette::Base, QColor(25, 25, 25));
  palette.setColor(QPalette::Window, QColor(53, 53, 53));
  palette.setColor(QPalette::Button, QColor(53, 53, 53));
  palette.setColor(QPalette::Link, QColor(42, 130, 218));
  palette.setColor(QPalette::Highlight, QColor(42, 130, 218));
  palette.setColor(QPalette::AlternateBase, QColor(53, 53, 53));

  QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
  QApplication::setPalette(palette);
}

/**
 * @brief Shows the attached joysticks in a QML window. The keyboard joystick is turned on so
 *        there is something to look at with no device attached, and the QJoysticks object is
 *        declared before the engine so that it outlives the QML that reads it.
 */
int main(int argc, char* argv[])
{
  QApplication app(argc, argv);
  configureDarkStyle();

  QJoysticks joysticks;
  joysticks.setVirtualJoystickRange(1);
  joysticks.setVirtualJoystickEnabled(true);
  joysticks.setVirtualJoystickAxisSensibility(0.7);

  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty(QStringLiteral("QJoysticks"), &joysticks);
  engine.load(QUrl(QStringLiteral("qrc:/main.qml")));
  if (engine.rootObjects().isEmpty())
    return 1;

  return QApplication::exec();
}
