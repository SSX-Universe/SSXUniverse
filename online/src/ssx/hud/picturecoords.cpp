// Copied from SSX (2000)'s decomp (ui/overlayman.cpp): changed only to run in SSX Online (// ONLINE:).
#include "hudworld.h"

namespace ssx::online::ssx1::hud {
// Descriptive name: puts one picture into the table. Retail clears it on the stack and stores only what isn't 0, as GCC
// does for an initialiser.
#define SET_PICTURE(index, texture, width, height, top, left, right, bottom)                                           \
    {                                                                                                                  \
        tOverlayPicture picture = { index, texture, width, height, top, left, right, bottom };                         \
        cAppMan::TheAppMan->Pictures[index] = picture;                                                                             \
    }

// Fills the table of the display's pictures: size, texture and where in the texture (in 255ths). The arguments after
// hud (which is not used) are the textures.
void setupPictures(int numb, int num2, int blay, int tlay, int trak, int bost, int wrm1,
                              int wrm2, int wrm3)
{
    SET_PICTURE(0, numb, 40.0f, 45.0f, 45.0f / 255.0f, 80.0f / 255.0f, 119.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(1, numb, 19.0f, 45.0f, 0.0f, 1.0f / 255.0f, 19.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(2, numb, 39.0f, 45.0f, 0.0f, 20.0f / 255.0f, 60.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(3, numb, 40.0f, 45.0f, 0.0f, 61.0f / 255.0f, 100.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(4, numb, 34.0f, 45.0f, 0.0f, 101.0f / 255.0f, 134.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(5, numb, 41.0f, 45.0f, 0.0f, 136.0f / 255.0f, 176.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(6, numb, 41.0f, 45.0f, 0.0f, 177.0f / 255.0f, 217.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(7, numb, 37.0f, 45.0f, 0.0f, 218.0f / 255.0f, 254.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(8, numb, 40.0f, 45.0f, 45.0f / 255.0f, 0.0f, 39.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(9, numb, 40.0f, 45.0f, 45.0f / 255.0f, 40.0f / 255.0f, 79.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(10, numb, 13.0f, 15.0f, 78.0f / 255.0f, 119.0f / 255.0f, 131.0f / 255.0f, 92.0f / 255.0f);
    SET_PICTURE(11, numb, 102.0f, 45.0f, 45.0f / 255.0f, 133.0f / 255.0f, 234.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(12, numb, 228.0f, 28.0f, 93.0f / 255.0f, 0.0f, 227.0f / 255.0f, 120.0f / 255.0f);
    SET_PICTURE(13, numb, 222.0f, 28.0f, 121.0f / 255.0f, 0.0f, 221.0f / 255.0f, 148.0f / 255.0f);
    SET_PICTURE(14, numb, 239.0f, 45.0f, 167.0f / 255.0f, 0.0f, 238.0f / 255.0f, 211.0f / 255.0f);
    SET_PICTURE(15, numb, 215.0f, 44.0f, 212.0f / 255.0f, 0.0f, 214.0f / 255.0f, 1.0f);
    SET_PICTURE(16, numb, 34.0f, 20.0f, 211.0f / 255.0f, 219.0f / 255.0f, 252.0f / 255.0f, 230.0f / 255.0f);
    SET_PICTURE(17, numb, 34.0f, 20.0f, 233.0f / 255.0f, 219.0f / 255.0f, 252.0f / 255.0f, 252.0f / 255.0f);
    SET_PICTURE(18, numb, 34.0f, 20.0f, 128.0f / 255.0f, 222.0f / 255.0f, 1.0f, 147.0f / 255.0f);
    SET_PICTURE(19, numb, 29.0f, 20.0f, 92.0f / 255.0f, 227.0f / 255.0f, 1.0f, 111.0f / 255.0f);
    SET_PICTURE(20, num2, 40.0f, 45.0f, 45.0f / 255.0f, 80.0f / 255.0f, 119.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(21, num2, 19.0f, 45.0f, 0.0f, 1.0f / 255.0f, 19.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(22, num2, 39.0f, 45.0f, 0.0f, 20.0f / 255.0f, 60.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(23, num2, 40.0f, 45.0f, 0.0f, 61.0f / 255.0f, 100.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(24, num2, 34.0f, 45.0f, 0.0f, 101.0f / 255.0f, 134.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(25, num2, 41.0f, 45.0f, 0.0f, 136.0f / 255.0f, 176.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(26, num2, 41.0f, 45.0f, 0.0f, 177.0f / 255.0f, 217.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(27, num2, 37.0f, 45.0f, 0.0f, 218.0f / 255.0f, 254.0f / 255.0f, 44.0f / 255.0f);
    SET_PICTURE(28, num2, 40.0f, 45.0f, 45.0f / 255.0f, 0.0f, 39.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(29, num2, 40.0f, 45.0f, 45.0f / 255.0f, 40.0f / 255.0f, 79.0f / 255.0f, 89.0f / 255.0f);
    SET_PICTURE(30, num2, 13.0f, 15.0f, 78.0f / 255.0f, 119.0f / 255.0f, 131.0f / 255.0f, 92.0f / 255.0f);
    SET_PICTURE(31, num2, 34.0f, 20.0f, 45.0f / 255.0f, 133.0f / 255.0f, 166.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(32, num2, 34.0f, 20.0f, 67.0f / 255.0f, 133.0f / 255.0f, 166.0f / 255.0f, 86.0f / 255.0f);
    SET_PICTURE(33, num2, 29.0f, 20.0f, 45.0f / 255.0f, 170.0f / 255.0f, 198.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(34, num2, 192.0f, 47.0f, 90.0f / 255.0f, 0.0f, 191.0f / 255.0f, 136.0f / 255.0f);
    SET_PICTURE(35, num2, 252.0f, 45.0f, 138.0f / 255.0f, 0.0f, 251.0f / 255.0f, 182.0f / 255.0f);
    SET_PICTURE(36, num2, 253.0f, 47.0f, 184.0f / 255.0f, 0.0f, 229.0f / 255.0f, 230.0f / 255.0f);
    SET_PICTURE(37, bost, 7.0f, 154.0f, 78.0f / 255.0f, 0.0f, 6.0f / 255.0f, 229.0f / 255.0f);
    SET_PICTURE(38, bost, 75.0f, 83.0f, 61.0f / 255.0f, 15.0f / 255.0f, 89.0f / 255.0f, 143.0f / 255.0f);
    SET_PICTURE(39, bost, 29.0f, 29.0f, 178.0f / 255.0f, 9.0f / 255.0f, 37.0f / 255.0f, 206.0f / 255.0f);
    SET_PICTURE(40, bost, 29.0f, 29.0f, 148.0f / 255.0f, 9.0f / 255.0f, 37.0f / 255.0f, 176.0f / 255.0f);
    SET_PICTURE(41, bost, 29.0f, 29.0f, 178.0f / 255.0f, 39.0f / 255.0f, 67.0f / 255.0f, 206.0f / 255.0f);
    SET_PICTURE(42, bost, 29.0f, 29.0f, 148.0f / 255.0f, 39.0f / 255.0f, 67.0f / 255.0f, 176.0f / 255.0f);
    SET_PICTURE(43, bost, 20.0f, 20.0f, 210.0f / 255.0f, 9.0f / 255.0f, 28.0f / 255.0f, 229.0f / 255.0f);
    SET_PICTURE(44, bost, 20.0f, 20.0f, 210.0f / 255.0f, 30.0f / 255.0f, 48.0f / 255.0f, 229.0f / 255.0f);
    SET_PICTURE(45, bost, 33.0f, 9.0f, 220.0f / 255.0f, 51.0f / 255.0f, 83.0f / 255.0f, 228.0f / 255.0f);
    SET_PICTURE(46, bost, 33.0f, 9.0f, 210.0f / 255.0f, 51.0f / 255.0f, 83.0f / 255.0f, 218.0f / 255.0f);
    SET_PICTURE(47, bost, 49.0f, 49.0f, 71.0f / 255.0f, 104.0f / 255.0f, 152.0f / 255.0f, 119.0f / 255.0f);
    SET_PICTURE(48, bost, 49.0f, 49.0f, 125.0f / 255.0f, 104.0f / 255.0f, 152.0f / 255.0f, 173.0f / 255.0f);
    SET_PICTURE(49, bost, 49.0f, 49.0f, 179.0f / 255.0f, 104.0f / 255.0f, 152.0f / 255.0f, 227.0f / 255.0f);
    SET_PICTURE(50, bost, 25.0f, 27.0f, 121.0f / 255.0f, 163.0f / 255.0f, 187.0f / 255.0f, 146.0f / 255.0f);
    SET_PICTURE(51, bost, 26.0f, 26.0f, 148.0f / 255.0f, 162.0f / 255.0f, 187.0f / 255.0f, 173.0f / 255.0f);
    SET_PICTURE(52, bost, 26.0f, 26.0f, 175.0f / 255.0f, 161.0f / 255.0f, 186.0f / 255.0f, 200.0f / 255.0f);
    SET_PICTURE(53, bost, 20.0f, 26.0f, 202.0f / 255.0f, 165.0f / 255.0f, 184.0f / 255.0f, 227.0f / 255.0f);
    SET_PICTURE(54, bost, 42.0f, 42.0f, 57.0f / 255.0f, 212.0f / 255.0f, 253.0f / 255.0f, 98.0f / 255.0f);
    SET_PICTURE(55, bost, 34.0f, 34.0f, 2.0f / 255.0f, 81.0f / 255.0f, 114.0f / 255.0f, 35.0f / 255.0f);
    SET_PICTURE(56, bost, 34.0f, 34.0f, 2.0f / 255.0f, 118.0f / 255.0f, 151.0f / 255.0f, 35.0f / 255.0f);
    SET_PICTURE(57, bost, 34.0f, 34.0f, 2.0f / 255.0f, 155.0f / 255.0f, 188.0f / 255.0f, 35.0f / 255.0f);
    SET_PICTURE(58, bost, 34.0f, 34.0f, 104.0f / 255.0f, 216.0f / 255.0f, 249.0f / 255.0f, 137.0f / 255.0f);
    SET_PICTURE(59, bost, 16.0f, 15.0f, 169.0f / 255.0f, 207.0f / 255.0f, 221.0f / 255.0f, 184.0f / 255.0f);
    SET_PICTURE(60, bost, 16.0f, 15.0f, 169.0f / 255.0f, 223.0f / 255.0f, 237.0f / 255.0f, 184.0f / 255.0f);
    SET_PICTURE(61, bost, 16.0f, 15.0f, 169.0f / 255.0f, 239.0f / 255.0f, 253.0f / 255.0f, 184.0f / 255.0f);
    SET_PICTURE(62, bost, 63.0f, 17.0f, 185.0f / 255.0f, 191.0f / 255.0f, 253.0f / 255.0f, 201.0f / 255.0f);
    SET_PICTURE(63, bost, 63.0f, 17.0f, 1.0f / 255.0f, 191.0f / 255.0f, 253.0f / 255.0f, 17.0f / 255.0f);
    SET_PICTURE(64, bost, 63.0f, 17.0f, 19.0f / 255.0f, 191.0f / 255.0f, 253.0f / 255.0f, 35.0f / 255.0f);
    SET_PICTURE(65, bost, 63.0f, 17.0f, 38.0f / 255.0f, 191.0f / 255.0f, 253.0f / 255.0f, 54.0f / 255.0f);
    SET_PICTURE(66, bost, 63.0f, 17.0f, 38.0f / 255.0f, 110.0f / 255.0f, 172.0f / 255.0f, 54.0f / 255.0f);
    SET_PICTURE(67, bost, 28.0f, 28.0f, 202.0f / 255.0f, 227.0f / 255.0f, 254.0f / 255.0f, 229.0f / 255.0f);
    SET_PICTURE(68, trak, 255.0f, 30.0f, 0.0f, 0.0f, 1.0f, 30.0f / 255.0f);
    SET_PICTURE(69, trak, 254.0f, 30.0f, 31.0f / 255.0f, 0.0f, 254.0f / 255.0f, 61.0f / 255.0f);
    SET_PICTURE(70, trak, 238.0f, 28.0f, 62.0f / 255.0f, 0.0f, 238.0f / 255.0f, 90.0f / 255.0f);
    SET_PICTURE(71, trak, 251.0f, 48.0f, 91.0f / 255.0f, 0.0f, 251.0f / 255.0f, 139.0f / 255.0f);
    SET_PICTURE(72, trak, 232.0f, 31.0f, 140.0f / 255.0f, 0.0f, 232.0f / 255.0f, 171.0f / 255.0f);
    SET_PICTURE(73, trak, 218.0f, 30.0f, 172.0f / 255.0f, 0.0f, 218.0f / 255.0f, 202.0f / 255.0f);
    SET_PICTURE(74, trak, 255.0f, 27.0f, 203.0f / 255.0f, 0.0f, 1.0f, 230.0f / 255.0f);
    SET_PICTURE(75, trak, 251.0f, 24.0f, 231.0f / 255.0f, 0.0f, 251.0f / 255.0f, 1.0f);
    SET_PICTURE(76, tlay, 198.0f, 256.0f, 0.0f, 60.0f / 255.0f, 1.0f, 1.0f);
    SET_PICTURE(77, tlay, 25.0f, 25.0f, 0.0f, 0.0f, 19.0f / 255.0f, 25.0f / 255.0f);
    SET_PICTURE(78, tlay, 1.0f, 1.0f, 140.0f / 255.0f, 140.0f / 255.0f, 140.0f / 255.0f, 140.0f / 255.0f);
    SET_PICTURE(79, tlay, 60.0f, 1.0f, 88.0f / 255.0f, 0.0f, 58.0f / 255.0f, 88.0f / 255.0f);
    SET_PICTURE(80, tlay, 60.0f, 60.0f, 27.0f / 255.0f, 0.0f, 58.0f / 255.0f, 87.0f / 255.0f);
    SET_PICTURE(81, tlay, 60.0f, 24.0f, 107.0f / 255.0f, 0.0f, 58.0f / 255.0f, 130.0f / 255.0f);
    SET_PICTURE(82, blay, 54.0f, 54.0f, 200.0f / 255.0f, 195.0f / 255.0f, 249.0f / 255.0f, 254.0f / 255.0f);
    SET_PICTURE(83, blay, 15.0f, 14.0f, 79.0f / 255.0f, 1.0f / 255.0f, 17.0f / 255.0f, 94.0f / 255.0f);
    SET_PICTURE(84, blay, 1.0f, 30.0f, 36.0f / 255.0f, 2.0f / 255.0f, 3.0f / 255.0f, 66.0f / 255.0f);
    SET_PICTURE(85, blay, 128.0f, 29.0f, 1.0f / 255.0f, 1.0f / 255.0f, 130.0f / 255.0f, 28.0f / 255.0f);
    SET_PICTURE(86, blay, 20.0f, 20.0f, 42.0f / 255.0f, 25.0f / 255.0f, 47.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(87, blay, 20.0f, 20.0f, 42.0f / 255.0f, 50.0f / 255.0f, 72.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(88, blay, 20.0f, 20.0f, 42.0f / 255.0f, 74.0f / 255.0f, 96.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(89, blay, 20.0f, 20.0f, 42.0f / 255.0f, 99.0f / 255.0f, 121.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(90, blay, 23.0f, 23.0f, 72.0f / 255.0f, 40.0f / 255.0f, 62.0f / 255.0f, 94.0f / 255.0f);
    SET_PICTURE(91, blay, 10.0f, 10.0f, 81.0f / 255.0f, 73.0f / 255.0f, 83.0f / 255.0f, 91.0f / 255.0f);
    SET_PICTURE(92, blay, 20.0f, 20.0f, 76.0f / 255.0f, 88.0f / 255.0f, 102.0f / 255.0f, 92.0f / 255.0f);
    SET_PICTURE(93, blay, 22.0f, 18.0f, 45.0f / 255.0f, 123.0f / 255.0f, 146.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(94, blay, 23.0f, 19.0f, 44.0f / 255.0f, 155.0f / 255.0f, 179.0f / 255.0f, 64.0f / 255.0f);
    SET_PICTURE(95, blay, 43.0f, 43.0f, 31.0f / 255.0f, 184.0f / 255.0f, 229.0f / 255.0f, 75.0f / 255.0f);
    SET_PICTURE(96, blay, 43.0f, 43.0f, 68.0f / 255.0f, 113.0f / 255.0f, 157.0f / 255.0f, 110.0f / 255.0f);
    SET_PICTURE(97, blay, 28.0f, 18.0f, 112.0f / 255.0f, 12.0f / 255.0f, 39.0f / 255.0f, 131.0f / 255.0f);
    SET_PICTURE(98, blay, 28.0f, 36.0f, 132.0f / 255.0f, 12.0f / 255.0f, 39.0f / 255.0f, 169.0f / 255.0f);
    SET_PICTURE(99, blay, 28.0f, 18.0f, 112.0f / 255.0f, 50.0f / 255.0f, 77.0f / 255.0f, 131.0f / 255.0f);
    SET_PICTURE(100, blay, 28.0f, 36.0f, 132.0f / 255.0f, 50.0f / 255.0f, 77.0f / 255.0f, 169.0f / 255.0f);
    SET_PICTURE(101, blay, 25.0f, 20.0f, 180.0f / 255.0f, 0.0f, 65.0f / 255.0f, 212.0f / 255.0f);
    SET_PICTURE(102, blay, 81.0f, 90.0f, 113.0f / 255.0f, 94.0f / 255.0f, 174.0f / 255.0f, 204.0f / 255.0f);
    SET_PICTURE(103, blay, 20.0f, 20.0f, 76.0f / 255.0f, 102.0f / 255.0f, 88.0f / 255.0f, 92.0f / 255.0f);
    SET_PICTURE(104, blay, 65.0f, 31.0f, 181.0f / 255.0f, 0.0f, 64.0f / 255.0f, 211.0f / 255.0f);
    SET_PICTURE(105, blay, 1.0f, 4.0f, 126.0f / 255.0f, 198.0f / 255.0f, 198.0f / 255.0f, 129.0f / 255.0f);
    SET_PICTURE(106, blay, 7.0f, 7.0f, 122.0f / 255.0f, 218.0f / 255.0f, 224.0f / 255.0f, 128.0f / 255.0f);
    SET_PICTURE(107, blay, 7.0f, 7.0f, 128.0f / 255.0f, 224.0f / 255.0f, 218.0f / 255.0f, 122.0f / 255.0f);
    SET_PICTURE(108, blay, 23.0f, 23.0f, 72.0f / 255.0f, 40.0f / 255.0f, 62.0f / 255.0f, 95.0f / 255.0f);
    SET_PICTURE(109, blay, 24.0f, 27.0f, 228.0f / 255.0f, 35.0f / 255.0f, 58.0f / 255.0f, 252.0f / 255.0f);
    SET_PICTURE(110, blay, 7.0f, 11.0f, 240.0f / 255.0f, 16.0f / 255.0f, 22.0f / 255.0f, 250.0f / 255.0f);
    SET_PICTURE(111, blay, 7.0f, 11.0f, 240.0f / 255.0f, 25.0f / 255.0f, 31.0f / 255.0f, 250.0f / 255.0f);
    SET_PICTURE(112, blay, 10.0f, 7.0f, 237.0f / 255.0f, 3.0f / 255.0f, 12.0f / 255.0f, 243.0f / 255.0f);
    SET_PICTURE(113, blay, 10.0f, 7.0f, 246.0f / 255.0f, 3.0f / 255.0f, 12.0f / 255.0f, 252.0f / 255.0f);
    SET_PICTURE(114, blay, 20.0f, 16.0f, 220.0f / 255.0f, 63.0f / 255.0f, 82.0f / 255.0f, 235.0f / 255.0f);
    SET_PICTURE(115, blay, 19.0f, 14.0f, 239.0f / 255.0f, 63.0f / 255.0f, 81.0f / 255.0f, 252.0f / 255.0f);
    SET_PICTURE(116, blay, 39.0f, 39.0f, 214.0f / 255.0f, 90.0f / 255.0f, 128.0f / 255.0f, 252.0f / 255.0f);
    SET_PICTURE(117, blay, 31.0f, 19.0f, 215.0f / 255.0f, 2.0f / 255.0f, 32.0f / 255.0f, 233.0f / 255.0f);
    SET_PICTURE(118, blay, 32.0f, 36.0f, 217.0f / 255.0f, 132.0f / 255.0f, 163.0f / 255.0f, 252.0f / 255.0f);
    SET_PICTURE(119, blay, 39.0f, 39.0f, 158.0f / 255.0f, 201.0f / 255.0f, 239.0f / 255.0f, 196.0f / 255.0f);
    SET_PICTURE(120, blay, 14.0f, 13.0f, 83.0f / 255.0f, 174.0f / 255.0f, 187.0f / 255.0f, 95.0f / 255.0f);
    SET_PICTURE(121, blay, 14.0f, 12.0f, 84.0f / 255.0f, 195.0f / 255.0f, 208.0f / 255.0f, 95.0f / 255.0f);
    SET_PICTURE(122, blay, 12.0f, 14.0f, 72.0f / 255.0f, 157.0f / 255.0f, 168.0f / 255.0f, 85.0f / 255.0f);
    SET_PICTURE(123, blay, 12.0f, 14.0f, 92.0f / 255.0f, 157.0f / 255.0f, 168.0f / 255.0f, 105.0f / 255.0f);
    SET_PICTURE(124, blay, 10.0f, 10.0f, 228.0f / 255.0f, 40.0f / 255.0f, 1.0f, 67.0f / 255.0f);
    SET_PICTURE(125, wrm1, 256.0f, 160.0f, 96.0f / 255.0f, 0.0f, 1.0f, 1.0f);
    SET_PICTURE(126, wrm1, 256.0f, 96.0f, 0.0f, 0.0f, 1.0f, 95.0f / 255.0f);
    SET_PICTURE(127, wrm2, 20.0f, 21.0f, 11.0f / 255.0f, 82.0f / 255.0f, 102.0f / 255.0f, 33.0f / 255.0f);
    SET_PICTURE(128, wrm2, 22.0f, 23.0f, 12.0f / 255.0f, 34.0f / 255.0f, 55.0f / 255.0f, 34.0f / 255.0f);
    SET_PICTURE(129, wrm2, 22.0f, 21.0f, 11.0f / 255.0f, 58.0f / 255.0f, 79.0f / 255.0f, 33.0f / 255.0f);
    SET_PICTURE(130, wrm2, 22.0f, 23.0f, 12.0f / 255.0f, 9.0f / 255.0f, 30.0f / 255.0f, 34.0f / 255.0f);
    SET_PICTURE(131, wrm2, 53.0f, 44.0f, 57.0f / 255.0f, 151.0f / 255.0f, 202.0f / 255.0f, 100.0f / 255.0f);
    SET_PICTURE(132, wrm2, 40.0f, 56.0f, 45.0f / 255.0f, 4.0f / 255.0f, 43.0f / 255.0f, 100.0f / 255.0f);
    SET_PICTURE(133, wrm2, 55.0f, 44.0f, 57.0f / 255.0f, 47.0f / 255.0f, 101.0f / 255.0f, 100.0f / 255.0f);
    SET_PICTURE(134, wrm2, 40.0f, 58.0f, 57.0f / 255.0f, 106.0f / 255.0f, 145.0f / 255.0f, 115.0f / 255.0f);
    SET_PICTURE(135, wrm2, 23.0f, 21.0f, 205.0f / 255.0f, 142.0f / 255.0f, 164.0f / 255.0f, 225.0f / 255.0f);
    SET_PICTURE(136, wrm2, 21.0f, 23.0f, 204.0f / 255.0f, 172.0f / 255.0f, 192.0f / 255.0f, 226.0f / 255.0f);
    SET_PICTURE(137, wrm2, 23.0f, 21.0f, 205.0f / 255.0f, 110.0f / 255.0f, 132.0f / 255.0f, 225.0f / 255.0f);
    SET_PICTURE(138, wrm2, 21.0f, 23.0f, 204.0f / 255.0f, 202.0f / 255.0f, 222.0f / 255.0f, 226.0f / 255.0f);
    SET_PICTURE(139, wrm2, 27.0f, 17.0f, 155.0f / 255.0f, 121.0f / 255.0f, 147.0f / 255.0f, 171.0f / 255.0f);
    SET_PICTURE(140, wrm2, 26.0f, 34.0f, 149.0f / 255.0f, 47.0f / 255.0f, 72.0f / 255.0f, 182.0f / 255.0f);
    SET_PICTURE(141, wrm2, 27.0f, 17.0f, 155.0f / 255.0f, 157.0f / 255.0f, 183.0f / 255.0f, 171.0f / 255.0f);
    SET_PICTURE(142, wrm2, 27.0f, 34.0f, 149.0f / 255.0f, 80.0f / 255.0f, 106.0f / 255.0f, 182.0f / 255.0f);
    SET_PICTURE(143, wrm2, 19.0f, 13.0f, 210.0f / 255.0f, 50.0f / 255.0f, 68.0f / 255.0f, 222.0f / 255.0f);
    SET_PICTURE(144, wrm2, 19.0f, 13.0f, 210.0f / 255.0f, 82.0f / 255.0f, 100.0f / 255.0f, 222.0f / 255.0f);
    SET_PICTURE(145, wrm3, 188.0f, 30.0f, 1.0f / 255.0f, 1.0f / 255.0f, 188.0f / 255.0f, 30.0f / 255.0f);

    // Two lists of sizes, one for each set of digits: of this table's pictures 0 to 9 and 20 to 29.
    for (int i = 0, j = 0; i < 10; i++, j++) {
        cAppMan::TheAppMan->Digits[i].Picture = j;
        cAppMan::TheAppMan->Digits[i].Width = cAppMan::TheAppMan->Pictures[j].Width;
        cAppMan::TheAppMan->Digits[i].Height = cAppMan::TheAppMan->Pictures[j].Height;
    }
    for (int i = 0, j = 20; i < 10; i++, j++) {
        cAppMan::TheAppMan->AltDigits[i].Picture = j;
        cAppMan::TheAppMan->AltDigits[i].Width = cAppMan::TheAppMan->Pictures[j].Width;
        cAppMan::TheAppMan->AltDigits[i].Height = cAppMan::TheAppMan->Pictures[j].Height;
    }
}

} // namespace ssx::online::ssx1::hud
