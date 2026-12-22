#!/bin/bash

# scp -r ../MvSkipListMap tkob@eagle.man.poznan.pl:~/lustre/
rsync -av src build.gradle settings.gradle *.sh tkob@eagle.man.poznan.pl:~/lustre/MvSkipListMap/
