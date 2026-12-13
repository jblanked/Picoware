#pragma once
#include "tile_game.hpp"
#include <QDialog>
#include <QWidget>
#include <functional>
class TileBoard;
class QLabel;

class TileWorkspace : public QWidget {
  public:
    TileWorkspace(TileGame &game, std::function<void()> beforeEdit, QWidget *parent, QWidget *commandHost);
    void refresh();
    void togglePlay();
    bool paused() const;
    std::function<bool()> applyNodes;
    void separatePlay();
    void stop();
    std::function<void(const QString &, bool, bool, const QString &)> controlsChanged;
  private:
    void settings();
    void syncControls();
    TileGame &game;
    std::function<void()> beforeEdit;
    TileBoard *board, *separate = nullptr;
    QDialog *window = nullptr;
    QWidget *tools;
    QLabel *separateHint = nullptr;
};

QWidget *playTileLevel(TileGame &game, QWidget *parent, std::function<void(bool)> done);
