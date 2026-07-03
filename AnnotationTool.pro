QT += core gui widgets charts sql

CONFIG += c++17
TEMPLATE = app
TARGET = AnnotationTool

SOURCES += \
    annotationcanvas.cpp \
    annotationdata.cpp \
    annotationviewmodel.cpp \
    main.cpp \
    mainwindow.cpp \
    trainingdialog.cpp \
    trainingprocess.cpp \
    yoloannotationio.cpp \
    quantizedialog.cpp \
    quantizeprocess.cpp \
    inferencedialog.cpp \
    inferenceprocess.cpp \
    statisticsmanager.cpp \
    statisticsdialog.cpp \
    categorymanager.cpp \
    categorydialog.cpp \
    datasetmanager.cpp \
    datasetdialog.cpp

HEADERS += \
    annotationcanvas.h \
    annotationdata.h \
    annotationviewmodel.h \
    mainwindow.h \
    trainingdialog.h \
    trainingprocess.h \
    yoloannotationio.h \
    quantizedialog.h \
    quantizeprocess.h \
    inferencedialog.h \
    inferenceprocess.h \
    statisticsmanager.h \
    statisticsdialog.h \
    categorymanager.h \
    categorydialog.h \
    datasetmanager.h \
    datasetdialog.h
