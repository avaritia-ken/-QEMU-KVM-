SHELL := /usr/bin/env bash

CONFIG ?= configs/android-x86.env

.PHONY: doctor download disk install live run up status adb list status-all gui clean-local clean-artifacts reset-local prepare-open-source check-open-source

doctor:
	./scripts/doctor.sh "$(CONFIG)"

download:
	./scripts/download-android-x86.sh "$(CONFIG)"

disk:
	./scripts/create-disk.sh "$(CONFIG)"

install:
	./scripts/run-installer.sh "$(CONFIG)"

live:
	./scripts/run-live.sh "$(CONFIG)"

run:
	./scripts/run-android.sh "$(CONFIG)"

up:
	./run.sh

status:
	./scripts/status.sh "$(CONFIG)"

adb:
	./scripts/connect-adb.sh "$(CONFIG)"

list:
	./vm.sh list

status-all:
	./vm.sh status all

gui:
	./gui.sh

clean-local:
	./scripts/cleanup-local.sh

clean-artifacts:
	./scripts/cleanup-artifacts.sh

reset-local:
	./scripts/reset-local.sh

prepare-open-source:
	./scripts/prepare-open-source.sh

check-open-source:
	./scripts/check-open-source.sh
