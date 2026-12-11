#!/usr/bin/env bash
# 一键打包 Android APK（暗蛆突围）
# 用法: ./package_android.sh [assembleDebug|assembleRelease]
set -e
cd "$(dirname "$0")/app"

TASK="${1:-assembleDebug}"

# Gradle 8.1.1 无法在 Java 25 上运行，这里用便携 JDK 17。
JAVA_HOME="/home/noi/dsh/jdk17/jdk-17.0.13+11"
GRADLE="/home/noi/dsh/gradle-8.1.1/bin/gradle"
# ~/.gradle 是只读的，把 Gradle 缓存指到可写目录。
export GRADLE_USER_HOME="/home/noi/dsh/gradle-home"
export JAVA_HOME

if [ ! -x "$GRADLE" ]; then
  echo "找不到 Gradle: $GRADLE" >&2
  echo "请先用 wrapper 下载： ./gradlew --version" >&2
  exit 1
fi
if [ ! -x "$JAVA_HOME/bin/java" ]; then
  echo "找不到 JDK17: $JAVA_HOME" >&2
  exit 1
fi

echo ">> $TASK  (JAVA_HOME=$JAVA_HOME)"
"$GRADLE" "$TASK"
echo ">> 完成。APK 在 app/build/outputs/apk/${TASK#assemble}/" 
