#pragma once
#include "project.hpp"

class QWidget;
struct NewGame {
    Starter starter;
    QString folder;
};

std::optional<NewGame> chooseNewGame(QWidget *parent);
