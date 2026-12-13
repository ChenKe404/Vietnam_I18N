#ifndef UTIL_HPP
#define UTIL_HPP

#include <QString>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QWidget>
#include "types.h"

inline QString to_qstr(const sstr& s) {
    return s.c_str();
}

inline sstr to_sstr(const QString& s) {
    return s.toStdString();
}

inline auto qLat(const char* text) {
    return QLatin1String(text);
}

inline auto qLat(char ch) {
    return QLatin1Char(ch);
}

inline bool warning(QWidget *parent, const QString &title, const QString &text) {
    return QMessageBox::warning(parent, title, text) == QMessageBox::Ok;
}

#define qLit(x) QStringLiteral(x)

#endif // UTIL_HPP
