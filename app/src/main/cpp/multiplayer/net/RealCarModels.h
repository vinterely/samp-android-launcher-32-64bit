#pragma once

// Flin custom_models.inc sends only the custom ID in WorldVehicleAdd.
namespace RealCar {
struct Entry {
    int id;
    int baseModel;
    const char* name;
};

inline constexpr Entry models[] = {
    {3215, 411, "Bugatti Chiron"},
    {3610, 579, "Mercedes G63 AMG 6x6"},
    {4546, 580, "Rolls-Royce Phantom"},
    {3222, 541, "Ferrari Pista 488"},
    {3248, 521, "Honda CB 1300"},
    {3349, 560, "Porsche Panamero Turbo"},
    {3219, 451, "McLaren 600LT"},
    {3201, 411, "Bentley Continental"},
    {3200, 579, "Bentley Bentayga"},
    {3194, 507, "Peugeot Pars ELX"},
    {3870, 579, "Mercedes G63"},
    {3239, 561, "Mercedes Maybach"},
    {3210, 415, "BMW M8"},
    {3429, 579, "Range Rover SVR"},
    {3233, 415, "Lexus LC"},
    {3245, 551, "SRT Dodge Charger"},
    {3974, 541, "Nissan GTR"},
    {3217, 579, "Cadillac Escalade"},
    {3247, 560, "Mercedes E63 AMG S"},
    {3235, 579, "Lexus LX570"},
    {3205, 560, "Mercedes AMG GT63"},
    {3231, 404, "Peugeot 207"},
    {3211, 579, "BMW X5M"},
    {3208, 560, "BMW M5 F90"},
    {3197, 411, "Audi R8"},
    {3204, 402, "BMW M4 F82"},
    {3227, 551, "Dena Plus"},
    {3206, 560, "BMW M5 E60"},
    {3199, 560, "Peugeot 405 SLX"},
    {3202, 550, "BMW E39"},
    {3254, 560, "Mercedes C63 AMG"},
    {3234, 490, "Toyota Land Cruiser"},
    {3218, 426, "Pride 131"},
    {4763, 579, "Tesla Cybertruck"},
    {3195, 507, "Peugeot 405 GLX"},
    {3883, 421, "Mercedes W124"},
    {3784, 551, "Mercedes 230"},
    {3611, 551, "Mercedes 190E"},
    {4766, 559, "Toyota Supra"},
    {4764, 426, "Toyota Chaser"},
    {3236, 415, "BMW I8"},
    {3196, 411, "Lamborghini Aventador"},
    {3207, 522, "Honda Repsol"},
    {3416, 580, "Paykan"},
    {3251, 521, "Honda CG 125"},
    {3198, 463, "Harley-Davidson"},
    {3224, 521, "Honda CBR 1000"},
    {3209, 404, "Peugeot 206"},
    {3871, 541, "Dodge Challenger"},
    {3220, 422, "Nissan Zamyad"},
    {3240, 579, "Hummer H2"},
    {4765, 581, "Suzuki Hayabusa"},
    {4545, 541, "Porsche 911"},
    {3212, 541, "Lamborghini Veneno Roadster"},
    {4785, 521, "BMW S1000"},
    {4786, 551, "Samand Soren"},
    {4787, 561, "Citroen Xantia"},
    {4788, 600, "Paykan Vanet"},
    {4789, 421, "Hummer H1 2006"},
    {4790, 461, "Suzuki B-King"},
    {4791, 541, "Pegassi Torero"},
    {4794, 579, "BMW X6M"},
    {5090, 562, "Nissan Skyline"},
    {5092, 402, "Ford Mustang"},
    {5097, 402, "Niva"},
    {5101, 467, "Ferrari F50"},
};

inline const Entry* find(int id) {
    if (id <= 611) return nullptr;
    if (id == 3229) id = 3196; // aventado.dff in the mobile data pack
    for (const auto& entry : models)
        if (entry.id == id) return &entry;
    return nullptr;
}

// Accept either installed Aventador ID, preferring the one sent by the server.
template<class Spawn>
bool spawn(int id, Spawn attempt, const char*& fallbackName) {
    fallbackName = nullptr;
    if (attempt(id)) return true;
    const auto* entry = find(id);
    if (!entry) return false;
    if (entry->id == 3196 && attempt(id == 3196 ? 3229 : 3196)) return true;
    if (!attempt(entry->baseModel)) return false;
    fallbackName = entry->name;
    return true;
}
}
