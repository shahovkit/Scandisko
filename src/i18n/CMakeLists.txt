# i18n: the translated strings (en, ru). QtCore only.
add_library(scandisko_i18n STATIC
    strings.cpp strings.h
)
scandisko_layer(scandisko_i18n)
target_link_libraries(scandisko_i18n PUBLIC Qt6::Core)
