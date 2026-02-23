import sys

# 비교할 두 파일 이름
BASELINE_FILE = 'baseline_results.txt'
ALEX_FILE = 'alex_results.txt'

def find_first_discrepancy():
    """
    두 병합 결과 로그 파일을 한 줄씩 비교하여
    가장 먼저 내용이 달라지는 부분을 찾아 출력합니다.
    """
    print(f"'{BASELINE_FILE}'와 '{ALEX_FILE}' 비교 시작...")
    
    line_number = 0
    
    try:
        # 두 파일을 동시에 엽니다.
        # 'latin-1' 인코딩은 원본 로그 파일처럼 바이너리 문자가 섞여있을 경우를 대비합니다.
        with open(BASELINE_FILE, 'r', encoding='latin-1') as f_base, \
             open(ALEX_FILE, 'r', encoding='latin-1') as f_alex:
            
            while True:
                line_number += 1
                
                # 각 파일에서 한 줄씩 읽기
                line_base = f_base.readline()
                line_alex = f_alex.readline()

                # 줄 끝의 공백(개행 문자 등) 제거
                line_base_clean = line_base.strip()
                line_alex_clean = line_alex.strip()

                # 두 파일 모두 끝에 도달했는지 확인
                is_base_eof = not line_base
                is_alex_eof = not line_alex

                # Case 1: 두 파일이 모두 끝났고, 모든 내용이 동일했음
                if is_base_eof and is_alex_eof:
                    print("\n--- 성공 ---")
                    print(f"파일 비교 완료: 총 {line_number - 1}줄. 두 파일이 동일합니다.")
                    print("병합 로직이 일치하는 것 같습니다.")
                    break

                # Case 2: 파일 길이가 다름 (한쪽이 먼저 끝남)
                if is_base_eof:
                    print(f"\n--- 불일치 발견 (파일 길이) ---")
                    print(f"오류 발생 라인: {line_number}")
                    print(f"  {BASELINE_FILE}: 파일 끝에 도달했습니다.")
                    print(f"  {ALEX_FILE}: 데이터가 더 남아있습니다: '{line_alex_clean}'")
                    break
                    
                if is_alex_eof:
                    print(f"\n--- 불일치 발견 (파일 길이) ---")
                    print(f"오류 발생 라인: {line_number}")
                    print(f"  {BASELINE_FILE}: 데이터가 더 남아있습니다: '{line_base_clean}'")
                    print(f"  {ALEX_FILE}: 파일 끝에 도달했습니다.")
                    break

                # Case 3: 두 라인의 내용이 다름 (★목표★)
                if line_base_clean != line_alex_clean:
                    print(f"\n--- 불일치 발견 (병합 로직) ---")
                    print(f"{line_number}번째 줄에서 병합 결과가 달라집니다:")
                    print(f"  {BASELINE_FILE}: {line_base_clean}")
                    print(f"  {ALEX_FILE}:   {line_alex_clean}")
                    
                    try:
                        # 오류가 발생한 VPN을 파싱하여 추가 정보 제공
                        vpn = line_base_clean.split()[0]
                        print(f"\n-> 이 차이는 VPN '{vpn}'을 처리하는 과정에서 발생한 것으로 보입니다.")
                    except Exception:
                        pass # 파싱 실패 시 무시
                        
                    break # 첫 번째 불일치 지점에서 중단
            
            # end while
            
    except FileNotFoundError as e:
        print(f"\n오류: 파일을 찾을 수 없습니다. '{BASELINE_FILE}'와 '{ALEX_FILE}' 파일이 모두 필요합니다.")
        print(f"누락된 파일: {e.filename}", file=sys.stderr)
    except Exception as e:
        print(f"\n스크립트 실행 중 알 수 없는 오류가 발생했습니다: {e}", file=sys.stderr)

if __name__ == "__main__":
    find_first_discrepancy()

