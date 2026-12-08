#ifndef THEME_HPP
#define THEME_HPP

#include <QString>

namespace Theme {

// Folha de estilo única da aplicação (aplicada em main.cpp).
// As telas só definem objectName/propriedades; as cores ficam todas aqui.
const QString &styleSheet();

} // namespace Theme

#endif // THEME_HPP
