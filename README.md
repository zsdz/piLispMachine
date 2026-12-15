# piLispMachine

piLispMachine is a toy lisp interpreter based on [Circle](https://github.com/rsta2/circle),[circle-stdlib](https://github.com/smuehlst/circle-stdlib) and [microlisp](https://github.com/lazear/microlisp).The effect on my `rpi4b-notebook`:

![1](./pic/rpi4bNotebookInside.jpg) 
![1](./pic/basicUseSample2.jpg)
![1](./pic/fileSystem1.jpg)
![1](./pic/editor.jpg)
![1](./pic/gnugo1.2.jpg)

## Use directly

You can copy the files of folder `out-of-the-box` to the sdcard that have been formated to FAT32,then you can use piLispMachine right now! 
(
these files may be the minimal files that rpi4 can start.
you can set width/height in cmdline.txt.I set it to 760/480,i feel it looks good on my 19-inch monitor
the config.txt is from `circle/boot/config64.txt`.this file can let rpi4 use `kernel-rpi4.img` as the `os img`
)

## Build

1. install and build circle-stdlib（it already include circle in floder `libs`）
2. clone this project under the circle-stdlib's sample folder
3. make

## Acknowledgments
[Circle](https://github.com/rsta2/circle)

[circle-stdlib](https://github.com/smuehlst/circle-stdlib)

[microlisp](https://github.com/lazear/microlisp)

[kilo](https://viewsourcecode.org/snaptoken/kilo/index.html)











