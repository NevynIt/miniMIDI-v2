export SDK=${SDK:-/mnt/data/android-sdk}
export JAVA_HOME=${JAVA_HOME:-$SDK/jdk-17.0.21.1+2}
export PATH="$JAVA_HOME/bin:${TOOLS:-$SDK/android-15}:$PATH"
JAR=${ANDROID_JAR:-$SDK/android-35/android.jar}
