import socket
import threading
import time
import select

def send_two_bytes_and_monitor(host, port, connection_id, timeout=30):
    """
    Открывает соединение, отправляет 0x0F 0x00, 
    отслеживает когда сервер закроет соединение
    """
    sock = None
    try:
        # Создаем сокет
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.settimeout(timeout)  # Общий таймаут
        
        # Подключаемся к серверу
        sock.connect((host, port))
        print(f"[{connection_id:03d}] ✓ Подключился к {host}:{port}")
        
        # Отправляем два байта: 0x0F 0x00
        data_to_send = bytes([0x0F, 0x00])
        bytes_sent = sock.send(data_to_send)
        print(f"[{connection_id:03d}] ✓ Отправил {bytes_sent} байт: {data_to_send.hex()}")
        
        # Меняем сокет в неблокирующий режим для мониторинга
        sock.setblocking(0)
        
        # Мониторим соединение на предмет закрытия сервером
        start_time = time.time()
        connection_closed = False
        close_reason = ""
        
        while time.time() - start_time < timeout:
            try:
                # Используем select для проверки состояния сокета
                readable, writable, exceptional = select.select([sock], [], [sock], 1)
                
                if sock in exceptional:
                    connection_closed = True
                    close_reason = "ошибка сокета"
                    break
                    
                if sock in readable:
                    # Пытаемся прочитать данные (если сервер что-то отправил)
                    try:
                        data = sock.recv(1024)
                        if not data:  # Пустые данные означают закрытие соединения
                            connection_closed = True
                            close_reason = "сервер закрыл соединение (получен EOF)"
                            break
                        else:
                            print(f"[{connection_id:03d}] ← Получено {len(data)} байт: {data.hex()}")
                            # Продолжаем мониторить
                    except ConnectionResetError:
                        connection_closed = True
                        close_reason = "соединение разорвано сервером (ConnectionResetError)"
                        break
                    except BlockingIOError:
                        # Нет данных для чтения, это нормально
                        pass
                
                # Проверяем, закрыт ли сокет (альтернативный способ)
                try:
                    # Пытаемся отправить 0 байт, чтобы проверить состояние
                    sock.send(b'')
                except (BrokenPipeError, ConnectionResetError, OSError) as e:
                    connection_closed = True
                    close_reason = f"сокет закрыт ({type(e).__name__})"
                    break
                    
            except select.error as e:
                print(f"[{connection_id:03d}] Ошибка select: {e}")
                connection_closed = True
                close_reason = "ошибка select"
                break
            except Exception as e:
                print(f"[{connection_id:03d}] Неожиданная ошибка: {e}")
                connection_closed = True
                close_reason = f"неожиданная ошибка: {type(e).__name__}"
                break
        
        if connection_closed:
            print(f"[{connection_id:03d}] ✗ Соединение закрыто сервером: {close_reason}")
        else:
            print(f"[{connection_id:03d}] ⏱ Таймаут ({timeout} сек), соединение всё ещё открыто")
            
        return connection_closed, close_reason
        
    except socket.timeout:
        print(f"[{connection_id:03d}] ✗ Таймаут при подключении")
        return True, "таймаут подключения"
    except ConnectionRefusedError:
        print(f"[{connection_id:03d}] ✗ Соединение отклонено")
        return True, "соединение отклонено"
    except Exception as e:
        print(f"[{connection_id:03d}] ✗ Ошибка: {e}")
        return True, f"ошибка: {type(e).__name__}"
    finally:
        # Всегда закрываем сокет в конце
        if sock:
            try:
                sock.close()
            except:
                pass

def run_test_with_monitoring(host, port, num_connections=10, timeout=30):
    """Запускает тест с мониторингом закрытия соединений"""
    results = []
    threads = []
    
    print(f"=" * 60)
    print(f"Начинаю тест: {num_connections} подключений к {host}:{port}")
    print(f"Таймаут мониторинга: {timeout} секунд")
    print(f"=" * 60)
    
    # Создаем и запускаем потоки для подключений
    for i in range(num_connections):
        thread = threading.Thread(
            target=lambda idx=i: results.append({
                'id': idx + 1,
                'result': send_two_bytes_and_monitor(host, port, idx + 1, timeout)
            }),
            daemon=True  # Потоки завершатся при завершении основной программы
        )
        threads.append(thread)
        thread.start()
        
        # Небольшая задержка между подключениями, чтобы не перегружать сервер
        time.sleep(0.05)
    
    # Ждем завершения всех потоков
    for i, thread in enumerate(threads):
        thread.join(timeout + 5)  # Даем дополнительное время
        if thread.is_alive():
            print(f"[{i+1:03d}] ⚠ Поток всё ещё выполняется после таймаута")
    
    # Анализируем результаты
    print(f"\n" + "=" * 60)
    print("СТАТИСТИКА:")
    print("=" * 60)
    
    closed_by_server = [r for r in results if r.get('result', (False, ''))[0]]
    still_open = [r for r in results if not r.get('result', (True, ''))[0]]
    
    print(f"Всего подключений: {len(results)}")
    print(f"Закрыто сервером: {len(closed_by_server)}")
    print(f"Остались открытыми: {len(still_open)}")
    
    if closed_by_server:
        print(f"\nПричины закрытия соединений:")
        reasons = {}
        for r in closed_by_server:
            conn_id = r['id']
            _, reason = r['result']
            reasons[reason] = reasons.get(reason, 0) + 1
            
        for reason, count in reasons.items():
            print(f"  {reason}: {count}")
    
    # Дополнительная статистика по времени закрытия
    print(f"\nПродолжительность теста: {timeout} секунд")
    
    # Даем возможность пользователю увидеть результаты перед выходом
    if still_open:
        print(f"\nНекоторые соединения остались открытыми.")
        print("Нажмите Ctrl+C для завершения.")
        try:
            while True:
                time.sleep(1)
        except KeyboardInterrupt:
            print("\nЗавершаю тест...")
    else:
        print("\nВсе соединения закрыты.")

def interactive_test():
    """Интерактивный режим тестирования"""
    print("TCP Тестер с мониторингом закрытия соединений")
    print("-" * 50)
    
    host = input("Хост [localhost]: ").strip()
    port = input("Порт [12345]: ").strip()
    connections = input("Количество подключений [10]: ").strip()
    timeout = input("Таймаут мониторинга (сек) [30]: ").strip()
    
    host = host or "localhost"
    port = int(port) if port else 12345
    connections = int(connections) if connections else 10
    timeout = int(timeout) if timeout else 30
    
    run_test_with_monitoring(host, port, connections, timeout)

if __name__ == "__main__":
    import sys
    
    if len(sys.argv) == 1:
        # Интерактивный режим
        interactive_test()
    elif len(sys.argv) == 4:
        # Командный режим: python script.py host port connections
        host = sys.argv[1]
        port = int(sys.argv[2])
        connections = int(sys.argv[3])
        run_test_with_monitoring(host, port, connections)
    else:
        print("Использование:")
        print("  python script.py                          # интерактивный режим")
        print("  python script.py <host> <port> <connections>")
        print("\nПример:")
        print("  python script.py localhost 8080 50")