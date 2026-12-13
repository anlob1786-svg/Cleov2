SDK := $(shell xcrun --sdk iphoneos --show-sdk-path)
CC_IOS = clang -arch arm64 -isysroot $(SDK) -miphoneos-version-min=12.0 -O2 \
  -dynamiclib -fvisibility=hidden

all: cleoloader_noop.dylib cleoloader_passive.dylib cleoloader.dylib

cleoloader_noop.dylib: cleo_loader.c fishhook.c fishhook.h
	$(CC_IOS) -DCLEO_MODE=0 -o $@ cleo_loader.c fishhook.c -install_name @executable_path/$@
	codesign -f -s - $@

cleoloader_passive.dylib: cleo_loader.c fishhook.c fishhook.h
	$(CC_IOS) -DCLEO_MODE=1 -o $@ cleo_loader.c fishhook.c -install_name @executable_path/$@
	codesign -f -s - $@

cleoloader.dylib: cleo_loader.c fishhook.c fishhook.h
	$(CC_IOS) -DCLEO_MODE=2 -o $@ cleo_loader.c fishhook.c -install_name @executable_path/$@
	codesign -f -s - $@

clean:
	rm -f *.dylib

