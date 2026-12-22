#!/bin/bash

ps aux|grep Heavy|tr -s " "  |cut -d" " -f 2|xargs kill -9
