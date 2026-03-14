
#include "MediaPlayer.h"

#include "MasterClock.h"

#include <QApplication>
#include <QWidget>
#include <QPainter>
#include <QImage>
#include <QTimer>
#include <QMainWindow>
#include <QVBoxLayout>


#include <iostream>

// On doit inclure les bibliothèques FFmpeg avec extern "C" car elles sont écrites en C
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}


const QString videoPath = "videos/sample_1280x720_surfing_with_audio.m4v";
//const QString videoPath = "videos/video.mp4";

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    QMainWindow mainWindow; 
    MasterClock* syncMediaclock = new MasterClock(&mainWindow);

    QWidget* centralWidget = new QWidget(&mainWindow);
    mainWindow.setCentralWidget(centralWidget);

    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);

    MediaPlayer* mediaPlayer = new MediaPlayer(syncMediaclock, centralWidget);
    mainLayout->addWidget(mediaPlayer);
    mainWindow.show();

    mediaPlayer->load(videoPath);
    mediaPlayer->play();

    return app.exec();
}