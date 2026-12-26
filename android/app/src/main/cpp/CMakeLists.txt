cmake_minimum_required(VERSION 3.22)
project(avuc C CXX)
set(CMAKE_CXX_STANDARD 17)
set(K ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../cekirdek)
add_library(avuc SHARED kopru.cpp ${K}/ev.cpp ${K}/kafa.cpp ${K}/el.cpp ${K}/konum.cpp ${K}/hareket.cpp ${K}/ayarla.cpp ${K}/doku.cpp
    ${K}/bilgisayar.cpp ${K}/../baglanti/protokol.cpp ${K}/../ucuncu/monocypher/monocypher.c)
target_compile_options(avuc PRIVATE -O2 -Wall)
target_link_libraries(avuc GLESv3 android log)
