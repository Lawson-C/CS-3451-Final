set -e

echo "Building project..."

cmake --build ./build/vs-x64 --config Release --target app

cd ./app
./../../build/vs-x64/app/Release

cd ../..