#!/bin/bash

# scp -r ../MvSkipListMap tkob@eagle.man.poznan.pl:~/lustre/
rsync -av src build.gradle settings.gradle *.sh tkobus@polluks:~/workspace-pp/MvSkipListMap/
