#pragma once
#include <QSoundEffect>
#include <QUrl>

inline void playChime(QSoundEffect *&sound, QObject *parent) {
    if (!sound) {
        sound = new QSoundEffect(parent);
        sound->setSource(QUrl("qrc:/scene/gem.wav"));
        sound->setVolume(.35);
    }
    sound->play();
}
