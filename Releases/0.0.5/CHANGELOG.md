# X-Engine Alpha 0.0.5

- Сцена выводится в отдельный render target.
- Добавлен half-resolution bright-pass для выделения ярких областей.
- Добавлено separable horizontal/vertical blur.
- Добавлен composite-проход смешивания bloom с исходной сценой.
- GPU timestamp включает стоимость всех проходов.
- Пересоздание bloom-ресурсов при resize.
