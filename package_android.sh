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

# 共享源码在仓库根的 src/，Android 工程编译的是 app/jni/src/ 里的副本，
# 所以每次打包前先同步一次（main.cpp 不在 CMake 源列表里，仅随副本保留）。
echo ">> sync src/ -> jni/src/"
cp -f ../src/*.cpp ../src/*.h jni/src/

echo ">> $TASK  (JAVA_HOME=$JAVA_HOME)"
"$GRADLE" "$TASK"

# 把产物同步到仓库根目录的 builds/（和桌面端发行包放一起），并给出固定文件名，
# 这样更新器下载到的总是同一个名字。
VARIANT="$(echo "${TASK#assemble}" | tr '[:upper:]' '[:lower:]')"
APK_DIR="build/outputs/apk/$VARIANT"
APK_SRC="$(ls -t "$APK_DIR"/*.apk 2>/dev/null | head -1 || true)"
if [ -n "$APK_SRC" ]; then
  mkdir -p ../builds
  cp -f "$APK_SRC" ../builds/maggot-breakout-debug.apk
  echo ">> 完成。APK 在 app/$APK_DIR/，已复制到 builds/maggot-breakout-debug.apk"
else
  echo ">> 完成。APK 在 app/$APK_DIR/（未找到 .apk 文件，跳过复制）"
fi
