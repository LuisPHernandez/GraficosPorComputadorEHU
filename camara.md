# Práctica: transformaciones y control de cámara

En esta entrega se pueden mover y girar los objetos de la escena y también la cámara. La cámara tiene dos modos: **vuelo** y **análisis**.

## Teclas principales

Con **c** se cambia entre mover el objeto, la cámara o las luces. Con **g** se cambia entre transformación local y global si estamos moviendo el objeto, y entre modo vuelo y modo análisis si estamos moviendo la cámara. Con **r** se activa la rotación y con **t** la traslación.

Las teclas **x**, **y** y **z** aplican la transformación, y en mayúscula lo hacen en el sentido contrario. Con **+** y **-** se agranda o encoge el objeto, o con la cámara se abre o cierra el campo de visión.

Además, **TAB** selecciona el siguiente objeto, **u** deshace la última transformación, **Supr** borra el objeto seleccionado y **f** carga un objeto desde un fichero. El programa escribe en la consola qué se está moviendo y en qué modo estamos.

## Transformar objetos

Con **r** se gira el objeto alrededor de los ejes X, Y o Z y con **t** se desplaza. En modo **local** el movimiento se hace según los ejes del propio objeto (por ejemplo, el avión gira sobre sí mismo aunque ya esté inclinado). En modo **global** se hace según los ejes del mundo.

Cada transformación se guarda en una lista, por eso con **u** se puede volver atrás paso a paso.

## Cámara en modo vuelo

Es como ir dentro de un avión: todo se hace desde el punto de vista de la propia cámara.

Con **x** la cámara gira para mirar a su derecha o a su izquierda. Con **y** gira para mirar arriba o abajo, según su propia orientación y no según la del mundo. Con **z** avanza o retrocede hacia donde está mirando, y esta tecla nunca gira, esté activa la rotación o la traslación.

## Cámara en modo análisis

Sirve para examinar el objeto seleccionado desde todos los lados. Al entrar en este modo (o al cambiar de objeto con TAB), la cámara se gira automáticamente para mirar al objeto.

Con **x** la cámara se mueve alrededor del objeto hacia su derecha o su izquierda, como si recorriera una esfera con el objeto en el centro, y siempre sigue mirándolo. Con **y** pasa lo mismo, pero hacia arriba o hacia abajo desde el punto de vista de la cámara.

Con **z** depende de lo que esté activo. Con la **traslación**, la cámara se acerca o se aleja del objeto, con una distancia mínima para que no lo atraviese. Con la **rotación**, la cámara gira sobre su propio eje de mira (roll), así que el objeto se ve girando pero sigue en el centro.

Para dar la vuelta alrededor del objeto, primero se lleva el objeto al origen visto desde la cámara, se aplica el giro y después se devuelve a su sitio. Así la distancia a la que está la cámara no cambia.
